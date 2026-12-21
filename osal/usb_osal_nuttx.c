/*
 * Copyright (c) 2024, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <nuttx/config.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>

#include <nuttx/clock.h>
#include <nuttx/fs/fs.h>
#include <nuttx/mutex.h>
#include <nuttx/kmalloc.h>
#include <nuttx/mqueue.h>
#include <nuttx/spinlock.h>
#include <nuttx/irq.h>
#include <nuttx/kthread.h>
#include <nuttx/wqueue.h>
#include <nuttx/semaphore.h>
#include <nuttx/sched.h>
#include <nuttx/signal.h>

#include "usb_config.h"
#include "usb_log.h"
#include "usb_osal.h"
#include "usb_errno.h"

struct mq_adpt {
    struct file mq;   /* Message queue handle */
    uint32_t msgsize; /* Message size */
    char name[sizeof("/tmp/") + 2 * sizeof(uintptr_t)];    /* Message queue name */
};

usb_osal_thread_t usb_osal_thread_create(const char *name, uint32_t stack_size, uint32_t prio, usb_thread_entry_t entry, void *args)
{
    USB_ASSERT_MSG((prio <= CONFIG_USBHOST_PSC_PRIO), "prio %u must be <= CONFIG_USBHOST_PSC_PRIO (%u)", (unsigned int)prio, (unsigned int)CONFIG_USBHOST_PSC_PRIO);

    int pid;
    char arg[2 * sizeof(uintptr_t) + 1];
    char *argv[] = { arg, NULL };

    if (!entry || prio > CONFIG_SCHED_HPWORKPRIORITY - SCHED_PRIORITY_MIN) {
        return NULL;
    }

    snprintf(arg, sizeof(arg), "%" PRIxPTR, (uintptr_t)args);
    pid = kthread_create(name, CONFIG_SCHED_HPWORKPRIORITY - prio, stack_size, (main_t)entry, argv);
    if (pid > 0) {
        return (usb_osal_thread_t)(uintptr_t)pid;
    } else {
        return NULL;
    }
}

void usb_osal_thread_delete(usb_osal_thread_t thread)
{
    pid_t pid = (pid_t)((uintptr_t)thread);

    kthread_delete(pid);
}

void usb_osal_thread_schedule_other(void)
{
    struct sched_param param;
    int old_priority;

    if (sched_getparam(0, &param) < 0) {
        return;
    }

    old_priority = param.sched_priority;
    param.sched_priority = SCHED_PRIORITY_MIN;
    if (sched_setparam(0, &param) < 0) {
        return;
    }

    sched_yield();
    param.sched_priority = old_priority;
    if (sched_setparam(0, &param) < 0) {
        USB_LOG_ERR("Failed to restore USB thread priority\r\n");
    }
}

usb_osal_sem_t usb_osal_sem_create(uint32_t initial_count)
{
    sem_t *sem = kmm_malloc(sizeof(*sem));

    if (sem == NULL) {
        return NULL;
    }

    if (nxsem_init(sem, 0, initial_count) < 0) {
        kmm_free(sem);
        return NULL;
    }

    if (nxsem_set_protocol(sem, SEM_PRIO_NONE) < 0) {
        nxsem_destroy(sem);
        kmm_free(sem);
        return NULL;
    }
    return sem;
}

usb_osal_sem_t usb_osal_sem_create_counting(void)
{
    return usb_osal_sem_create(0);
}

void usb_osal_sem_delete(usb_osal_sem_t sem)
{
    nxsem_destroy((sem_t *)sem);
    kmm_free(sem);
}

int usb_osal_sem_take(usb_osal_sem_t sem, uint32_t timeout)
{
    int ret;

    if (timeout == 0) {
        ret = nxsem_trywait((sem_t *)sem);
    } else if (timeout == USB_OSAL_WAITING_FOREVER) {
        ret = nxsem_wait_uninterruptible((sem_t *)sem);
    } else {
        ret = nxsem_tickwait_uninterruptible((sem_t *)sem, MSEC2TICK((uint64_t)timeout));
    }
    if (ret == -ETIMEDOUT || ret == -EAGAIN) {
        return -USB_ERR_TIMEOUT;
    }
    return ret == 0 ? 0 : -USB_ERR_INVAL;
}

int usb_osal_sem_give(usb_osal_sem_t sem)
{
    return nxsem_post((sem_t *)sem) == 0 ? 0 : -USB_ERR_INVAL;
}

void usb_osal_sem_reset(usb_osal_sem_t sem)
{
    nxsem_reset((sem_t *)sem, 0);
}

usb_osal_mutex_t usb_osal_mutex_create(void)
{
    int ret;
    mutex_t *mutex;
    int tmp;

    tmp = sizeof(mutex_t);
    mutex = kmm_malloc(tmp);
    if (!mutex) {
        //printf("ERROR: Failed to alloc %d memory\n", tmp);
        return NULL;
    }

    ret = nxmutex_init(mutex);
    if (ret) {
        //printf("ERROR: Failed to initialize mutex error=%d\n", ret);
        kmm_free(mutex);
        return NULL;
    }

    return (usb_osal_mutex_t)mutex;
}

void usb_osal_mutex_delete(usb_osal_mutex_t mutex)
{
    mutex_t *__mutex = (mutex_t *)mutex;

    nxmutex_destroy(__mutex);
    kmm_free(__mutex);
}

int usb_osal_mutex_take(usb_osal_mutex_t mutex)
{
    int ret;
    mutex_t *__mutex = (mutex_t *)mutex;

    ret = nxmutex_lock(__mutex);
    if (ret) {
        return -USB_ERR_INVAL;
    } else {
        return 0;
    }
}

int usb_osal_mutex_give(usb_osal_mutex_t mutex)
{
    int ret;
    mutex_t *__mutex = (mutex_t *)mutex;

    ret = nxmutex_unlock(__mutex);
    if (ret) {
        return -USB_ERR_INVAL;
    } else {
        return 0;
    }
}

usb_osal_mq_t usb_osal_mq_create(uint32_t max_msgs)
{
    struct mq_attr attr;
    struct mq_adpt *mq_adpt;
    int ret;

    mq_adpt = (struct mq_adpt *)kmm_malloc(sizeof(struct mq_adpt));

    if (!mq_adpt) {
        //printf("ERROR: Failed to kmm_malloc\n");
        return NULL;
    }

    snprintf(mq_adpt->name, sizeof(mq_adpt->name),
             "/tmp/%" PRIxPTR, (uintptr_t)mq_adpt);

    attr.mq_maxmsg = max_msgs;
    attr.mq_msgsize = sizeof(uintptr_t);
    attr.mq_curmsgs = 0;
    attr.mq_flags = 0;

    ret = file_mq_open(&mq_adpt->mq, mq_adpt->name,
                       O_RDWR | O_CREAT, 0644, &attr);

    if (ret < 0) {
        //printf("ERROR: Failed to create mqueue\n");
        kmm_free(mq_adpt);
        return NULL;
    }

    mq_adpt->msgsize = sizeof(uintptr_t);
    return (usb_osal_mq_t)mq_adpt;
}

void usb_osal_mq_delete(usb_osal_mq_t mq)
{
    struct mq_adpt *mq_adpt = (struct mq_adpt *)mq;

    file_mq_close(&mq_adpt->mq);
    file_mq_unlink(mq_adpt->name);
    kmm_free(mq_adpt);
}

int usb_osal_mq_send(usb_osal_mq_t mq, uintptr_t addr)
{
    struct mq_adpt *mq_adpt = (struct mq_adpt *)mq;
    int ret;

    /* send mq from isr, do not use timeout*/
    ret = file_mq_send(&mq_adpt->mq, (const char *)&addr, mq_adpt->msgsize, 0);
    if (ret < 0) {
        return -USB_ERR_INVAL;
    } else {
        return 0;
    }
}

int usb_osal_mq_recv(usb_osal_mq_t mq, uintptr_t *addr, uint32_t timeout)
{
    struct mq_adpt *mq_adpt = mq;
    ssize_t ret;

    if (timeout == USB_OSAL_WAITING_FOREVER) {
        ret = file_mq_receive(&mq_adpt->mq, (char *)addr, mq_adpt->msgsize, NULL);
    } else {
        ret = file_mq_tickreceive(&mq_adpt->mq, (char *)addr, mq_adpt->msgsize, NULL, MSEC2TICK((uint64_t)timeout));
    }
    if (ret == -ETIMEDOUT || ret == -EAGAIN) {
        return -USB_ERR_TIMEOUT;
    }
    return ret < 0 ? -USB_ERR_INVAL : 0;
}

struct usb_nuttx_timer {
    struct usb_osal_timer timer;
    struct work_s work;
    bool active;
};

static void os_timer_callback(void *arg)
{
    struct usb_nuttx_timer *ctx = arg;
    struct usb_osal_timer *timer = &ctx->timer;
    irqstate_t flags = enter_critical_section();

    if (!ctx->active) {
        leave_critical_section(flags);
        return;
    }

    /* Arm first so the handler can stop or delete its own timer. */
    if (timer->is_period) {
        usb_osal_timer_start(timer);
    } else {
        ctx->active = false;
    }
    leave_critical_section(flags);
    timer->handler(timer->argument);
}

struct usb_osal_timer *usb_osal_timer_create(const char *name, uint32_t timeout_ms, usb_timer_handler_t handler, void *argument, bool is_period)
{
    struct usb_nuttx_timer *ctx;

    (void)name;

    ctx = kmm_zalloc(sizeof(*ctx));
    if (ctx == NULL) {
        return NULL;
    }

    ctx->timer.handler = handler;
    ctx->timer.argument = argument;
    ctx->timer.timeout_ms = timeout_ms;
    ctx->timer.is_period = is_period;
    ctx->timer.timer = &ctx->work;
    return &ctx->timer;
}

void usb_osal_timer_delete(struct usb_osal_timer *timer)
{
    usb_osal_timer_stop(timer);
    work_cancel_sync(LPWORK, timer->timer);
    kmm_free(timer);
}

void usb_osal_timer_start(struct usb_osal_timer *timer)
{
    struct usb_nuttx_timer *ctx = (struct usb_nuttx_timer *)timer;
    irqstate_t flags = enter_critical_section();

    ctx->active = work_queue(LPWORK, &ctx->work, os_timer_callback, ctx, MSEC2TICK((uint64_t)timer->timeout_ms)) == 0;
    leave_critical_section(flags);
}

void usb_osal_timer_stop(struct usb_osal_timer *timer)
{
    struct usb_nuttx_timer *ctx = (struct usb_nuttx_timer *)timer;
    irqstate_t flags = enter_critical_section();

    ctx->active = false;
    work_cancel(LPWORK, &ctx->work);
    leave_critical_section(flags);
}

size_t usb_osal_enter_critical_section(void)
{
    irqstate_t flags;

    flags = enter_critical_section();

    return (size_t)flags;
}

void usb_osal_leave_critical_section(size_t flag)
{
    leave_critical_section(flag);
}

void usb_osal_msleep(uint32_t delay)
{
    useconds_t usec = delay * 1000;

    nxsig_usleep(usec);
}

void *usb_osal_malloc(size_t size)
{
    return kmm_malloc(size);
}

void usb_osal_free(void *ptr)
{
    kmm_free(ptr);
}
