/*
 * Copyright (c) 2024, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usb_osal.h"
#include "usb_errno.h"
#include "usb_util.h"
#include "usb_config.h"
#include "usb_log.h"
#include "tx_api.h"
#include "tx_thread.h"
#include "tx_timer.h"

extern TX_BYTE_POOL usb_byte_pool; // define usb_byte_pool and call usb_osal_init first

usb_osal_mq_t usb_osal_mq;

struct usb_osal_threadx {
    TX_THREAD thread; /* Must stay first so tx_byte_release can use the thread handle. */
    usb_thread_entry_t entry;
    void *args;
};

static void usb_osal_thread_entry(ULONG input)
{
    struct usb_osal_threadx *ctx = (struct usb_osal_threadx *)tx_thread_identify();

    (void)input;
    ctx->entry(ctx->args);
}

usb_osal_thread_t usb_osal_thread_create(const char *name, uint32_t stack_size, uint32_t prio, usb_thread_entry_t entry, void *args)
{
    struct usb_osal_threadx *ctx;
    VOID *mem;
    CHAR *stack;
    CHAR *thread_name = TX_NULL;
    size_t name_size = name ? strlen(name) + 1 : 0;
    UINT status;

    USB_ASSERT_MSG((prio <= CONFIG_USBHOST_PSC_PRIO), "prio %u must be <= CONFIG_USBHOST_PSC_PRIO (%u)", (unsigned int)prio, (unsigned int)CONFIG_USBHOST_PSC_PRIO);

    status = tx_byte_allocate(&usb_byte_pool, &mem, sizeof(*ctx) + stack_size + name_size, TX_NO_WAIT);
    if (status != TX_SUCCESS) {
        return NULL;
    }

    ctx = mem;
    ctx->entry = entry;
    ctx->args = args;
    stack = (CHAR *)(ctx + 1);
    if (name) {
        thread_name = stack + stack_size;
        memcpy(thread_name, name, name_size);
    }

    status = tx_thread_create(&ctx->thread, thread_name, usb_osal_thread_entry, 0, stack, stack_size,
                              prio, prio, TX_NO_TIME_SLICE, TX_AUTO_START);
    if (status != TX_SUCCESS) {
        tx_byte_release(mem);
        return NULL;
    }

    return &ctx->thread;
}

void usb_osal_thread_delete(usb_osal_thread_t thread)
{
    UINT status;

    if (thread == NULL) {
        uintptr_t addr = (uintptr_t)tx_thread_identify();
        if (!addr) {
            return;
        }

        do {
            status = tx_queue_send(usb_osal_mq, &addr, TX_WAIT_FOREVER);
        } while (status == TX_WAIT_ABORTED);
        USB_ASSERT_MSG(status == TX_SUCCESS, "Queue thread for deletion failed, status %u", status);
        /* The reaper may preempt us during the send. Otherwise wait for it here. */
        tx_thread_suspend((TX_THREAD *)addr);
        return;
    }

    tx_thread_terminate(thread);
    tx_thread_delete(thread);
    tx_byte_release(thread);
}

void usb_osal_thread_schedule_other(void)
{
    TX_THREAD *current_thread = tx_thread_identify();
    UINT old_priority;

    if (tx_thread_priority_change(current_thread, TX_MAX_PRIORITIES - 1, &old_priority) != TX_SUCCESS) {
        return;
    }

    tx_thread_relinquish();

    tx_thread_priority_change(current_thread, old_priority, &old_priority);
}

struct usb_osal_threadx_sem {
    TX_SEMAPHORE sem;
    ULONG max_count;
};

static usb_osal_sem_t usb_osal_threadx_sem_create(uint32_t initial_count, ULONG max_count)
{
    struct usb_osal_threadx_sem *ctx;

    if (max_count == 0 || initial_count > max_count) {
        return NULL;
    }

    ctx = usb_osal_malloc(sizeof(*ctx));
    if (ctx == NULL) {
        return NULL;
    }

    ctx->max_count = max_count;
    if (tx_semaphore_create(&ctx->sem, "usbh_sem", initial_count) != TX_SUCCESS) {
        usb_osal_free(ctx);
        return NULL;
    }
    return ctx;
}

usb_osal_sem_t usb_osal_sem_create(uint32_t initial_count)
{
    return usb_osal_threadx_sem_create(initial_count, 1);
}

usb_osal_sem_t usb_osal_sem_create_counting(void)
{
    return usb_osal_threadx_sem_create(0, (ULONG)-1);
}

void usb_osal_sem_delete(usb_osal_sem_t sem)
{
    tx_semaphore_delete((TX_SEMAPHORE *)sem);
    tx_byte_release(sem);
}

int usb_osal_sem_take(usb_osal_sem_t sem, uint32_t timeout)
{
    int ret = 0;

    ret = tx_semaphore_get((TX_SEMAPHORE *)sem, timeout);
    if (ret == TX_SUCCESS) {
        ret = 0;
    } else if ((ret == TX_WAIT_ABORTED) || (ret == TX_NO_INSTANCE)) {
        ret = -USB_ERR_TIMEOUT;
    } else {
        ret = -USB_ERR_INVAL;
    }

    return (int)ret;
}

int usb_osal_sem_give(usb_osal_sem_t sem)
{
    struct usb_osal_threadx_sem *ctx = sem;

    return (tx_semaphore_ceiling_put(&ctx->sem, ctx->max_count) == TX_SUCCESS) ? 0 : -USB_ERR_INVAL;
}

void usb_osal_sem_reset(usb_osal_sem_t sem)
{
    while (tx_semaphore_get((TX_SEMAPHORE *)sem, TX_NO_WAIT) == TX_SUCCESS) {
    }
}

usb_osal_mutex_t usb_osal_mutex_create(void)
{
    TX_MUTEX *mutex_ptr = usb_osal_malloc(sizeof(TX_MUTEX));
    if (mutex_ptr == NULL) {
        return NULL;
    }

    if (tx_mutex_create(mutex_ptr, "usbh_mutex", TX_INHERIT) != TX_SUCCESS) {
        usb_osal_free(mutex_ptr);
        return NULL;
    }
    return (usb_osal_mutex_t)mutex_ptr;
}

void usb_osal_mutex_delete(usb_osal_mutex_t mutex)
{
    tx_mutex_delete((TX_MUTEX *)mutex);
    tx_byte_release(mutex);
}

int usb_osal_mutex_take(usb_osal_mutex_t mutex)
{
    int ret = 0;

    ret = tx_mutex_get((TX_MUTEX *)mutex, TX_WAIT_FOREVER);
    if (ret == TX_SUCCESS) {
        ret = 0;
    } else if ((ret == TX_WAIT_ABORTED) || (ret == TX_NO_INSTANCE)) {
        ret = -USB_ERR_TIMEOUT;
    } else {
        ret = -USB_ERR_INVAL;
    }

    return (int)ret;
}

int usb_osal_mutex_give(usb_osal_mutex_t mutex)
{
    return (tx_mutex_put((TX_MUTEX *)mutex) == TX_SUCCESS) ? 0 : -USB_ERR_INVAL;
}

usb_osal_mq_t usb_osal_mq_create(uint32_t max_msgs)
{
    TX_QUEUE *queue_ptr;
    size_t offset = USB_ALIGN_UP(sizeof(TX_QUEUE), sizeof(ULONG));

    queue_ptr = usb_osal_malloc(offset + sizeof(uintptr_t) * max_msgs);
    if (queue_ptr == NULL) {
        return NULL;
    }

    if (tx_queue_create(queue_ptr, "usbh_mq", sizeof(uintptr_t) / sizeof(ULONG), (CHAR *)queue_ptr + offset, sizeof(uintptr_t) * max_msgs) != TX_SUCCESS) {
        usb_osal_free(queue_ptr);
        return NULL;
    }
    return (usb_osal_mq_t)queue_ptr;
}

void usb_osal_mq_delete(usb_osal_mq_t mq)
{
    tx_queue_delete((TX_QUEUE *)mq);
    tx_byte_release(mq);
}

int usb_osal_mq_send(usb_osal_mq_t mq, uintptr_t addr)
{
    ULONG wait = TX_NO_WAIT;

    if (TX_THREAD_GET_SYSTEM_STATE() == 0) {
#ifndef TX_TIMER_PROCESS_IN_ISR
        if (tx_thread_identify() != &_tx_timer_thread)
#endif
        {
            wait = TX_WAIT_FOREVER;
        }
    }
    return (tx_queue_send((TX_QUEUE *)mq, &addr, wait) == TX_SUCCESS) ? 0 : -USB_ERR_INVAL;
}

int usb_osal_mq_recv(usb_osal_mq_t mq, uintptr_t *addr, uint32_t timeout)
{
    int ret = 0;

    ret = tx_queue_receive((TX_QUEUE *)mq, addr, timeout);
    if (ret == TX_SUCCESS) {
        ret = 0;
    } else if (ret == TX_QUEUE_EMPTY) {
        ret = -USB_ERR_TIMEOUT;
    } else {
        ret = -USB_ERR_INVAL;
    }

    return (int)ret;
}

static void usb_osal_timer_entry(ULONG input)
{
    struct usb_osal_timer *timer = (struct usb_osal_timer *)(uintptr_t)input;

    timer->handler(timer->argument);
}

struct usb_osal_timer *usb_osal_timer_create(const char *name, uint32_t timeout_ms, usb_timer_handler_t handler, void *argument, bool is_period)
{
    TX_TIMER *timer_ptr = TX_NULL;
    struct usb_osal_timer *timer;

    timer = usb_osal_malloc(sizeof(struct usb_osal_timer));
    if (timer == TX_NULL) {
        return NULL;
    }
    memset(timer, 0, sizeof(struct usb_osal_timer));

    timer_ptr = usb_osal_malloc(sizeof(TX_TIMER));
    if (timer_ptr == TX_NULL) {
        tx_byte_release(timer);
        return NULL;
    }

    timer->handler = handler;
    timer->argument = argument;
    timer->timer = timer_ptr;
    timer->timeout_ms = timeout_ms;
    timer->is_period = is_period;
    if (tx_timer_create(timer_ptr, (CHAR *)name, usb_osal_timer_entry, (ULONG)(uintptr_t)timer, 1, is_period ? 1 : 0,
                        TX_NO_ACTIVATE) != TX_SUCCESS) {
        tx_byte_release(timer_ptr);
        tx_byte_release(timer);
        return NULL;
    }
    return timer;
}

void usb_osal_timer_delete(struct usb_osal_timer *timer)
{
    tx_timer_deactivate((TX_TIMER *)timer->timer);
    tx_timer_delete((TX_TIMER *)timer->timer);
    tx_byte_release(timer->timer);
    tx_byte_release(timer);
}

void usb_osal_timer_start(struct usb_osal_timer *timer)
{
    if (tx_timer_change((TX_TIMER *)timer->timer, timer->timeout_ms, timer->is_period ? timer->timeout_ms : 0) == TX_SUCCESS) {
        /* Call the tx_timer_activate to activates the specified application
            timer. The expiration routines of timers that expire at the same
            time are executed in the order they were activated. */
        if (tx_timer_activate((TX_TIMER *)timer->timer) == TX_SUCCESS) {
            /* Return osOK for success */
        } else {
            /* Return osErrorResource in case of error */
        }
    } else {
    }
}

void usb_osal_timer_stop(struct usb_osal_timer *timer)
{
    tx_timer_deactivate((TX_TIMER *)timer->timer);
}

size_t usb_osal_enter_critical_section(void)
{
    TX_INTERRUPT_SAVE_AREA

    TX_DISABLE

    return interrupt_save;
}

void usb_osal_leave_critical_section(size_t flag)
{
    TX_INTERRUPT_SAVE_AREA

    interrupt_save = flag;
    TX_RESTORE
}

void usb_osal_msleep(uint32_t delay)
{
#if TX_TIMER_TICKS_PER_SECOND != 1000
#error "TX_TIMER_TICKS_PER_SECOND must be 1000"
#endif
    tx_thread_sleep(delay);
}

void *usb_osal_malloc(size_t size)
{
    VOID *pointer;

    if (tx_byte_allocate(&usb_byte_pool, &pointer, size, TX_NO_WAIT) != TX_SUCCESS) {
        return NULL;
    }

    return pointer;
}

void usb_osal_free(void *ptr)
{
    tx_byte_release(ptr);
}

static void usb_osal_thread(CONFIG_USB_OSAL_THREAD_SET_ARGV)
{
    int ret;
    uintptr_t addr;

    (void)argument;
    while (1) {
        ret = usb_osal_mq_recv(usb_osal_mq, &addr, TX_WAIT_FOREVER);
        if (ret < 0) {
            continue;
        }
        usb_osal_thread_delete((usb_osal_thread_t)addr);
    }
}

void usb_osal_init(uint8_t *mem, uint32_t mem_size)
{
    usb_osal_thread_t thread;
    UINT status;

    status = tx_byte_pool_create(&usb_byte_pool, "usb byte pool", mem, mem_size);
    USB_ASSERT_MSG(status == TX_SUCCESS, "Create USB byte pool failed, status %u", status);

    usb_osal_mq = usb_osal_mq_create(32);
    if (usb_osal_mq == NULL) {
        USB_LOG_ERR("Create usb_osal_mq failed\r\n");
        while (1) {
        }
    }

    thread = usb_osal_thread_create("usb_osal", 2048, 10, usb_osal_thread, NULL);
    if (thread == NULL) {
        USB_LOG_ERR("Create usb_osal_thread failed\r\n");
        while (1) {
        }
    }
}
