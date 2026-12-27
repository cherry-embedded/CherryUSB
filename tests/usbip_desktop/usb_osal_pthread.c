/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * OSAL subset used by the desktop VHCI example (Linux and MinGW winpthreads).
 */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <time.h>
#include "usb_errno.h"
#include "usb_osal.h"

struct thread_args {
    usb_thread_entry_t entry;
    void *arg;
};

struct semaphore {
    pthread_mutex_t lock;
    pthread_cond_t changed;
    uint32_t count;
    uint32_t limit;
};

struct message_queue {
    usb_osal_sem_t items;
    uint32_t capacity;
    uint32_t head;
    uint32_t count;
    uintptr_t messages[];
};

static pthread_mutex_t g_critical;
static pthread_once_t g_once = PTHREAD_ONCE_INIT;

static void *thread_start(void *arg)
{
    struct thread_args args = *(struct thread_args *)arg;

    free(arg);
    args.entry(args.arg);
    return NULL;
}

usb_osal_thread_t usb_osal_thread_create(const char *name, uint32_t stack_size, uint32_t prio, usb_thread_entry_t entry, void *args)
{
    pthread_t thread;
    struct thread_args *start = malloc(sizeof(*start));

    /* Use the system's default stack size and scheduling policy. */
    (void)name;
    (void)stack_size;
    (void)prio;
    if (!start) {
        return NULL;
    }
    start->entry = entry;
    start->arg = args;
    if (pthread_create(&thread, NULL, thread_start, start) != 0) {
        free(start);
        return NULL;
    }
    pthread_detach(thread);
    return (usb_osal_thread_t)(uintptr_t)thread;
}

void usb_osal_thread_delete(usb_osal_thread_t thread)
{
    if (!thread) {
        pthread_exit(NULL);
    }
    pthread_cancel((pthread_t)(uintptr_t)thread);
}

void usb_osal_thread_schedule_other(void)
{
    sched_yield();
}

usb_osal_sem_t usb_osal_sem_create(uint32_t initial_count)
{
    struct semaphore *sem = calloc(1, sizeof(*sem));

    if (!sem || pthread_mutex_init(&sem->lock, NULL) != 0) {
        free(sem);
        return NULL;
    }
    if (pthread_cond_init(&sem->changed, NULL) != 0) {
        pthread_mutex_destroy(&sem->lock);
        free(sem);
        return NULL;
    }
    sem->count = initial_count;
    sem->limit = 1;
    return sem;
}

usb_osal_sem_t usb_osal_sem_create_counting(void)
{
    struct semaphore *sem = usb_osal_sem_create(0);

    if (sem) {
        sem->limit = UINT32_MAX;
    }
    return sem;
}

void usb_osal_sem_delete(usb_osal_sem_t handle)
{
    struct semaphore *sem = handle;

    pthread_cond_destroy(&sem->changed);
    pthread_mutex_destroy(&sem->lock);
    free(sem);
}

int usb_osal_sem_take(usb_osal_sem_t handle, uint32_t timeout)
{
    struct semaphore *sem = handle;
    struct timespec deadline;
    int ret = 0;

    if (timeout != USB_OSAL_WAITING_FOREVER) {
        clock_gettime(CLOCK_REALTIME, &deadline);
        deadline.tv_nsec += (timeout % 1000U) * 1000000L;
        deadline.tv_sec += timeout / 1000U + deadline.tv_nsec / 1000000000L;
        deadline.tv_nsec %= 1000000000L;
    }

    pthread_mutex_lock(&sem->lock);
    while (!sem->count && !ret) {
        if (timeout == USB_OSAL_WAITING_FOREVER) {
            ret = pthread_cond_wait(&sem->changed, &sem->lock);
        } else if (timeout == 0) {
            ret = ETIMEDOUT;
        } else {
            ret = pthread_cond_timedwait(&sem->changed, &sem->lock, &deadline);
        }
    }
    if (!ret) {
        sem->count--;
    }
    pthread_mutex_unlock(&sem->lock);
    return ret == ETIMEDOUT ? -USB_ERR_TIMEOUT : (ret ? -USB_ERR_IO : 0);
}

int usb_osal_sem_give(usb_osal_sem_t handle)
{
    struct semaphore *sem = handle;
    int ret = -USB_ERR_BUSY;

    pthread_mutex_lock(&sem->lock);
    if (sem->count < sem->limit) {
        sem->count++;
        pthread_cond_signal(&sem->changed);
        ret = 0;
    }
    pthread_mutex_unlock(&sem->lock);
    return ret;
}

void usb_osal_sem_reset(usb_osal_sem_t handle)
{
    struct semaphore *sem = handle;

    pthread_mutex_lock(&sem->lock);
    sem->count = 0;
    pthread_mutex_unlock(&sem->lock);
}

usb_osal_mutex_t usb_osal_mutex_create(void)
{
    pthread_mutex_t *mutex = malloc(sizeof(*mutex));

    if (!mutex || pthread_mutex_init(mutex, NULL) != 0) {
        free(mutex);
        return NULL;
    }
    return mutex;
}

void usb_osal_mutex_delete(usb_osal_mutex_t mutex)
{
    pthread_mutex_destroy(mutex);
    free(mutex);
}

int usb_osal_mutex_take(usb_osal_mutex_t mutex)
{
    return pthread_mutex_lock(mutex) ? -USB_ERR_IO : 0;
}

int usb_osal_mutex_give(usb_osal_mutex_t mutex)
{
    return pthread_mutex_unlock(mutex) ? -USB_ERR_IO : 0;
}

usb_osal_mq_t usb_osal_mq_create(uint32_t max_msgs)
{
    struct message_queue *mq = calloc(1, sizeof(*mq) + max_msgs * sizeof(uintptr_t));

    if (mq) {
        mq->capacity = max_msgs;
        mq->items = usb_osal_sem_create_counting();
        if (!mq->items) {
            free(mq);
            return NULL;
        }
    }
    return mq;
}

void usb_osal_mq_delete(usb_osal_mq_t handle)
{
    struct message_queue *mq = handle;

    usb_osal_sem_delete(mq->items);
    free(mq);
}

int usb_osal_mq_send(usb_osal_mq_t handle, uintptr_t addr)
{
    struct message_queue *mq = handle;
    size_t flags = usb_osal_enter_critical_section();

    if (mq->count == mq->capacity) {
        usb_osal_leave_critical_section(flags);
        return -USB_ERR_BUSY;
    }
    mq->messages[(mq->head + mq->count) % mq->capacity] = addr;
    mq->count++;
    usb_osal_sem_give(mq->items);
    usb_osal_leave_critical_section(flags);
    return 0;
}

int usb_osal_mq_recv(usb_osal_mq_t handle, uintptr_t *addr, uint32_t timeout)
{
    struct message_queue *mq = handle;
    size_t flags;
    int ret = usb_osal_sem_take(mq->items, timeout);

    if (ret < 0) {
        return ret;
    }
    flags = usb_osal_enter_critical_section();
    *addr = mq->messages[mq->head];
    mq->head = (mq->head + 1) % mq->capacity;
    mq->count--;
    usb_osal_leave_critical_section(flags);
    return 0;
}

static void critical_init(void)
{
    pthread_mutexattr_t attr;

    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&g_critical, &attr);
    pthread_mutexattr_destroy(&attr);
}

size_t usb_osal_enter_critical_section(void)
{
    pthread_once(&g_once, critical_init);
    pthread_mutex_lock(&g_critical);
    return 0;
}

void usb_osal_leave_critical_section(size_t flag)
{
    (void)flag;
    pthread_mutex_unlock(&g_critical);
}

void usb_osal_msleep(uint32_t delay)
{
    struct timespec ts = { delay / 1000U, (delay % 1000U) * 1000000L };

    while (nanosleep(&ts, &ts) < 0 && errno == EINTR) {
    }
}

void *usb_osal_malloc(size_t size)
{
    return malloc(size);
}

void usb_osal_free(void *ptr)
{
    free(ptr);
}
