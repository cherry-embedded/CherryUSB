/*
 * Copyright (c) 2025-2026 sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <version.h>
#if (KERNELVERSION >= 0x3020000)
#include <zephyr/kernel.h>
#else
#include <kernel.h>
#endif

#include "usb_osal.h"
#include "usb_errno.h"
#include "usb_config.h"
#include "usb_log.h"

struct usb_zephyr_thread {
    void *fifo_reserved;
    struct k_thread thread;
};

static K_FIFO_DEFINE(release_fifo);

static void release_thread_handler(struct k_work *work)
{
    struct usb_zephyr_thread *ctx;

    (void)work;
    while ((ctx = k_fifo_get(&release_fifo, K_NO_WAIT)) != NULL) {
        if (k_thread_join(&ctx->thread, K_FOREVER) == 0) {
            k_free(ctx);
        }
    }
}

static K_WORK_DEFINE(release_work, release_thread_handler);

usb_osal_thread_t usb_osal_thread_create(const char *name, uint32_t stack_size, uint32_t prio, usb_thread_entry_t entry, void *args)
{
    struct usb_zephyr_thread *ctx;
    size_t offset = ROUND_UP(sizeof(*ctx), Z_KERNEL_STACK_OBJ_ALIGN);
    size_t stack_len = K_KERNEL_STACK_LEN(stack_size);
    k_thread_stack_t *stack;
    k_tid_t tid;

    USB_ASSERT_MSG((prio <= CONFIG_USBHOST_PSC_PRIO), "prio %u must be <= CONFIG_USBHOST_PSC_PRIO (%u)", (unsigned int)prio, (unsigned int)CONFIG_USBHOST_PSC_PRIO);

    if (stack_len < stack_size) {
        return NULL;
    }
    ctx = k_aligned_alloc(MAX(__alignof__(*ctx), Z_KERNEL_STACK_OBJ_ALIGN), offset + stack_len);
    if (ctx == NULL) {
        return NULL;
    }

    stack = (k_thread_stack_t *)((uint8_t *)ctx + offset);
    tid = k_thread_create(&ctx->thread, stack, stack_size, entry, args, NULL, NULL, prio, 0, K_FOREVER);
#if defined(CONFIG_THREAD_NAME)
    k_thread_name_set(tid, name);
#else
    (void)name;
#endif
    k_thread_start(tid);
    return tid;
}

void usb_osal_thread_delete(usb_osal_thread_t thread)
{
    struct usb_zephyr_thread *ctx;

    if (thread == NULL) {
        ctx = CONTAINER_OF(k_current_get(), struct usb_zephyr_thread, thread);
        k_fifo_put(&release_fifo, ctx);
        k_work_submit(&release_work);
        k_thread_abort(&ctx->thread);
        return;
    }

    ctx = CONTAINER_OF((struct k_thread *)thread, struct usb_zephyr_thread, thread);
    k_thread_abort(&ctx->thread);
    k_free(ctx);
}

void usb_osal_thread_schedule_other(void)
{
#if (KERNELVERSION >= 0x3070000)
    struct k_thread *current_thread = k_sched_current_thread_query();
#else
    struct k_thread *current_thread = z_current_get();
#endif
    const int old_priority = k_thread_priority_get(current_thread);

    k_thread_priority_set(current_thread, K_LOWEST_APPLICATION_THREAD_PRIO);

    k_yield();

    k_thread_priority_set(current_thread, old_priority);
}

usb_osal_sem_t usb_osal_sem_create(uint32_t initial_count)
{
    struct k_sem *sem;

    sem = k_malloc(sizeof(struct k_sem));
    if (sem == NULL) {
        return NULL;
    }
    k_sem_init(sem, initial_count, 1);

    return (usb_osal_sem_t)sem;
}

usb_osal_sem_t usb_osal_sem_create_counting(void)
{
    struct k_sem *sem;

    sem = k_malloc(sizeof(struct k_sem));
    if (sem == NULL) {
        return NULL;
    }
    k_sem_init(sem, 0, K_SEM_MAX_LIMIT);

    return (usb_osal_sem_t)sem;
}

void usb_osal_sem_delete(usb_osal_sem_t sem)
{
    k_free(sem);
}

int usb_osal_sem_take(usb_osal_sem_t sem, uint32_t timeout)
{
    if (timeout == USB_OSAL_WAITING_FOREVER) {
        return (k_sem_take((struct k_sem *)sem, K_FOREVER) == 0) ? 0 : -USB_ERR_TIMEOUT;
    } else {
        return (k_sem_take((struct k_sem *)sem, K_MSEC(timeout)) == 0) ? 0 : -USB_ERR_TIMEOUT;
    }
}

int usb_osal_sem_give(usb_osal_sem_t sem)
{
    k_sem_give((struct k_sem *)sem);

    return 0;
}

void usb_osal_sem_reset(usb_osal_sem_t sem)
{
    k_sem_reset((struct k_sem *)sem);
}

usb_osal_mutex_t usb_osal_mutex_create(void)
{
    struct k_mutex *mutex;

    mutex = k_malloc(sizeof(struct k_mutex));
    if (mutex == NULL) {
        return NULL;
    }
    k_mutex_init(mutex);

    return (usb_osal_mutex_t)mutex;
}

void usb_osal_mutex_delete(usb_osal_mutex_t mutex)
{
    k_free((struct k_mutex *)mutex);
}

int usb_osal_mutex_take(usb_osal_mutex_t mutex)
{
    return (k_mutex_lock((struct k_mutex *)mutex, K_FOREVER) == 0) ? 0 : -USB_ERR_TIMEOUT;
}

int usb_osal_mutex_give(usb_osal_mutex_t mutex)
{
    return (k_mutex_unlock((struct k_mutex *)mutex) == 0) ? 0 : -USB_ERR_INVAL;
}

usb_osal_mq_t usb_osal_mq_create(uint32_t max_msgs)
{
    struct k_msgq *msgq;

    msgq = k_malloc(sizeof(struct k_msgq));
    if (msgq == NULL) {
        return NULL;
    }
    if (k_msgq_alloc_init(msgq, sizeof(uintptr_t), max_msgs) != 0) {
        k_free(msgq);
        return NULL;
    }

    return (usb_osal_mq_t)msgq;
}

void usb_osal_mq_delete(usb_osal_mq_t mq)
{
    struct k_msgq *msgq;

    msgq = (struct k_msgq *)mq;

    k_msgq_purge(msgq);
    if (k_msgq_cleanup(msgq) == 0) {
        k_free(msgq);
    }
}

int usb_osal_mq_send(usb_osal_mq_t mq, uintptr_t addr)
{
    struct k_msgq *msgq;

    msgq = (struct k_msgq *)mq;

    if (k_is_in_isr()) {
        return (k_msgq_put(msgq, &addr, K_NO_WAIT) == 0) ? 0 : -USB_ERR_TIMEOUT;
    } else {
        return (k_msgq_put(msgq, &addr, K_FOREVER) == 0) ? 0 : -USB_ERR_TIMEOUT;
    }
}

int usb_osal_mq_recv(usb_osal_mq_t mq, uintptr_t *addr, uint32_t timeout)
{
    struct k_msgq *msgq;

    msgq = (struct k_msgq *)mq;

    if (k_is_in_isr()) {
        return (k_msgq_get(msgq, addr, K_NO_WAIT) == 0) ? 0 : -USB_ERR_TIMEOUT;
    } else {
        if (timeout == USB_OSAL_WAITING_FOREVER) {
            return (k_msgq_get(msgq, addr, K_FOREVER) == 0) ? 0 : -USB_ERR_TIMEOUT;
        } else {
            return (k_msgq_get(msgq, addr, K_MSEC(timeout)) == 0) ? 0 : -USB_ERR_TIMEOUT;
        }
    }
}

struct usb_zephyr_timer {
    struct usb_osal_timer timer;
    struct k_work_delayable work;
};

static void zephyr_timer_wrapper(struct k_work *work)
{
    struct usb_zephyr_timer *ctx = CONTAINER_OF(k_work_delayable_from_work(work), struct usb_zephyr_timer, work);
    struct usb_osal_timer *timer = &ctx->timer;

    /* Arm first so the callback can stop its own periodic timer. */
    if (timer->is_period) {
        k_work_schedule(&ctx->work, K_MSEC(timer->timeout_ms));
    }
    timer->handler(timer->argument);
}

struct usb_osal_timer *usb_osal_timer_create(const char *name, uint32_t timeout_ms, usb_timer_handler_t handler, void *argument, bool is_period)
{
    struct usb_zephyr_timer *ctx = k_malloc(sizeof(*ctx));

    (void)name;
    if (ctx == NULL) {
        return NULL;
    }

    ctx->timer.handler = handler;
    ctx->timer.argument = argument;
    ctx->timer.is_period = is_period;
    ctx->timer.timeout_ms = timeout_ms;
    ctx->timer.timer = &ctx->work;
    k_work_init_delayable(&ctx->work, zephyr_timer_wrapper);
    return &ctx->timer;
}

void usb_osal_timer_delete(struct usb_osal_timer *timer)
{
    struct usb_zephyr_timer *ctx = CONTAINER_OF(timer, struct usb_zephyr_timer, timer);
    struct k_work_sync sync;

    k_work_cancel_delayable_sync(&ctx->work, &sync);
    k_free(ctx);
}

void usb_osal_timer_start(struct usb_osal_timer *timer)
{
    k_work_reschedule(timer->timer, K_MSEC(timer->timeout_ms));
}

void usb_osal_timer_stop(struct usb_osal_timer *timer)
{
    k_work_cancel_delayable(timer->timer);
}

size_t usb_osal_enter_critical_section(void)
{
    return irq_lock();
}

void usb_osal_leave_critical_section(size_t flag)
{
    irq_unlock(flag);
}

void usb_osal_msleep(uint32_t delay)
{
    k_sleep(K_MSEC(delay));
}

void *usb_osal_malloc(size_t size)
{
    return k_malloc(size);
}

void usb_osal_free(void *ptr)
{
    k_free(ptr);
}
