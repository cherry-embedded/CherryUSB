/*
 * Copyright (c) 2025, HPMicro
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usb_osal.h"
#include "usb_errno.h"
#include "usb_config.h"
#include "usb_log.h"

#include "los_interrupt.h"
#include "los_task.h"
#include "los_queue.h"
#include "los_sem.h"
#include "los_mux.h"
#include "los_memory.h"
#include "los_swtmr.h"
#include "los_tick.h"

/* LiteOS-M IDs start at zero. Reserve NULL for OSAL creation failures. */
static void *usb_osal_liteos_handle(UINT32 id)
{
    return (void *)((uintptr_t)id + 1U);
}

static UINT32 usb_osal_liteos_id(void *handle)
{
    return (UINT32)((uintptr_t)handle - 1U);
}

static UINT32 usb_osal_liteos_ticks(uint32_t ms)
{
    uint64_t ticks = ((uint64_t)ms * LOSCFG_BASE_CORE_TICK_PER_SECOND + OS_SYS_MS_PER_SECOND - 1U) / OS_SYS_MS_PER_SECOND;

    return ticks >= LOS_WAIT_FOREVER ? LOS_WAIT_FOREVER - 1U : (UINT32)ticks;
}

static UINT32 usb_osal_liteos_timeout(uint32_t timeout)
{
    return timeout == USB_OSAL_WAITING_FOREVER ? LOS_WAIT_FOREVER : usb_osal_liteos_ticks(timeout);
}

usb_osal_thread_t usb_osal_thread_create(const char *name, uint32_t stack_size, uint32_t prio, usb_thread_entry_t entry, void *args)
{
    USB_ASSERT_MSG((prio <= CONFIG_USBHOST_PSC_PRIO), "prio %u must be <= CONFIG_USBHOST_PSC_PRIO (%u)", (unsigned int)prio, (unsigned int)CONFIG_USBHOST_PSC_PRIO);

    UINT32 task_id;
    UINT32 ret;

    if (prio >= OS_TASK_PRIORITY_LOWEST) {
        return NULL;
    }

    TSK_INIT_PARAM_S task_init_param = {
        .usTaskPrio = prio,
        .pfnTaskEntry = (TSK_ENTRY_FUNC)entry,
        .uwStackSize = stack_size,
        .uwArg = (UINT32)args,
        .pcName = (CHAR *)name
    };

    ret = LOS_TaskCreate(&task_id, &task_init_param);
    if (ret != LOS_OK) {
        return NULL;
    }

    return usb_osal_liteos_handle(task_id);
}

void usb_osal_thread_delete(usb_osal_thread_t thread)
{
    UINT32 task_id = thread ? usb_osal_liteos_id(thread) : LOS_CurTaskIDGet();

    LOS_TaskDelete(task_id);
}

void usb_osal_thread_schedule_other(void)
{
    UINT32 task_id = LOS_CurTaskIDGet();
    const UINT16 old_priority = LOS_TaskPriGet(task_id);

    LOS_TaskPriSet(task_id, OS_TASK_PRIORITY_LOWEST);

    LOS_TaskYield();

    LOS_TaskPriSet(task_id, old_priority);
}

usb_osal_sem_t usb_osal_sem_create(uint32_t initial_count)
{
    UINT32 sem_handle;
    UINT32 ret;

    if (initial_count > 1) {
        return NULL;
    }

    ret = LOS_BinarySemCreate(initial_count, &sem_handle);
    if (ret != LOS_OK) {
        return NULL;
    }
    return usb_osal_liteos_handle(sem_handle);
}

usb_osal_sem_t usb_osal_sem_create_counting(void)
{
    UINT32 sem_handle;

    if (LOS_SemCreate(0, &sem_handle) != LOS_OK) {
        return NULL;
    }
    return usb_osal_liteos_handle(sem_handle);
}

void usb_osal_sem_delete(usb_osal_sem_t sem)
{
    UINT32 sem_handle = usb_osal_liteos_id(sem);

    LOS_SemDelete(sem_handle);
}

int usb_osal_sem_take(usb_osal_sem_t sem, uint32_t timeout)
{
    UINT32 sem_handle = usb_osal_liteos_id(sem);
    UINT32 ret;

    if (OS_INT_ACTIVE) {
        return -USB_ERR_INVAL;
    }

    ret = LOS_SemPend(sem_handle, usb_osal_liteos_timeout(timeout));

    return ret == LOS_OK ? 0 : -USB_ERR_TIMEOUT;
}

int usb_osal_sem_give(usb_osal_sem_t sem)
{
    UINT32 sem_handle = usb_osal_liteos_id(sem);
    UINT32 ret;

    ret = LOS_SemPost(sem_handle);

    return ret == LOS_OK ? 0 : -USB_ERR_TIMEOUT;
}

void usb_osal_sem_reset(usb_osal_sem_t sem)
{
    UINT32 sem_handle = usb_osal_liteos_id(sem);

    /* LiteOS-M only allows LOS_SemPend in task context. */
    if (OS_INT_ACTIVE) {
        return;
    }

    while (LOS_SemPend(sem_handle, LOS_NO_WAIT) == LOS_OK) {
    }
}

usb_osal_mutex_t usb_osal_mutex_create(void)
{
    UINT32 mux_handle;
    UINT32 ret;

    ret = LOS_MuxCreate(&mux_handle);
    if (ret != LOS_OK) {
        return NULL;
    }
    return usb_osal_liteos_handle(mux_handle);
}

void usb_osal_mutex_delete(usb_osal_mutex_t mutex)
{
    UINT32 mux_handle = usb_osal_liteos_id(mutex);

    LOS_MuxDelete(mux_handle);
}

int usb_osal_mutex_take(usb_osal_mutex_t mutex)
{
    UINT32 mux_handle = usb_osal_liteos_id(mutex);
    UINT32 ret;

    ret = LOS_MuxPend(mux_handle, LOS_WAIT_FOREVER);

    return ret == LOS_OK ? 0 : -USB_ERR_TIMEOUT;
}

int usb_osal_mutex_give(usb_osal_mutex_t mutex)
{
    UINT32 mux_handle = usb_osal_liteos_id(mutex);
    UINT32 ret;

    ret = LOS_MuxPost(mux_handle);

    return ret == LOS_OK ? 0 : -USB_ERR_TIMEOUT;
}

usb_osal_mq_t usb_osal_mq_create(uint32_t max_msgs)
{
    UINT32 queue_id;
    UINT32 ret;

    ret = LOS_QueueCreate(NULL, max_msgs, &queue_id, 0, sizeof(uintptr_t));
    if (ret != LOS_OK) {
        return NULL;
    }
    return usb_osal_liteos_handle(queue_id);
}

void usb_osal_mq_delete(usb_osal_mq_t mq)
{
    UINT32 queue_id = usb_osal_liteos_id(mq);

    LOS_QueueDelete(queue_id);
}

int usb_osal_mq_send(usb_osal_mq_t mq, uintptr_t addr)
{
    UINT32 queue_id = usb_osal_liteos_id(mq);
    UINT32 ret;
    UINT32 timeout = OS_INT_ACTIVE ? LOS_NO_WAIT : LOS_WAIT_FOREVER;

    ret = LOS_QueueWriteCopy(queue_id, &addr, sizeof(addr), timeout);

    return ret == LOS_OK ? 0 : -USB_ERR_TIMEOUT;
}

int usb_osal_mq_recv(usb_osal_mq_t mq, uintptr_t *addr, uint32_t timeout)
{
    UINT32 queue_id = usb_osal_liteos_id(mq);
    UINT32 ret;
    UINT32 size = sizeof(*addr);
    UINT32 ticks = OS_INT_ACTIVE ? LOS_NO_WAIT : usb_osal_liteos_timeout(timeout);

    ret = LOS_QueueReadCopy(queue_id, addr, &size, ticks);

    return ret == LOS_OK ? 0 : -USB_ERR_TIMEOUT;
}

struct usb_osal_timer *usb_osal_timer_create(const char *name, uint32_t timeout_ms, usb_timer_handler_t handler, void *argument, bool is_period)
{
    UINT32 timer_id;
    UINT32 ret;
    struct usb_osal_timer *timer_handle;

    timer_handle = usb_osal_malloc(sizeof(struct usb_osal_timer));
    if (timer_handle == NULL) {
        return NULL;
    }
    memset(timer_handle, 0x00, sizeof(struct usb_osal_timer));

    ret = LOS_SwtmrCreate(usb_osal_liteos_ticks(timeout_ms),
                          is_period ? LOS_SWTMR_MODE_PERIOD : LOS_SWTMR_MODE_NO_SELFDELETE,
                          (SWTMR_PROC_FUNC)handler, &timer_id, (UINT32)argument
#if (LOSCFG_BASE_CORE_SWTMR_ALIGN == 1)
                          ,
                          OS_SWTMR_ROUSES_IGNORE, OS_SWTMR_ALIGN_INSENSITIVE
#endif
    );

    if (ret != LOS_OK) {
        usb_osal_free(timer_handle);
        return NULL;
    }

    timer_handle->handler = handler;
    timer_handle->argument = argument;
    timer_handle->is_period = is_period;
    timer_handle->timeout_ms = timeout_ms;
    timer_handle->timer = usb_osal_liteos_handle(timer_id);

    return timer_handle;
}

void usb_osal_timer_delete(struct usb_osal_timer *timer)
{
    UINT32 timer_id = usb_osal_liteos_id(timer->timer);

    LOS_SwtmrDelete(timer_id);
    usb_osal_free(timer);
}

void usb_osal_timer_start(struct usb_osal_timer *timer)
{
    UINT32 timer_id = usb_osal_liteos_id(timer->timer);

    LOS_SwtmrStart(timer_id);
}

void usb_osal_timer_stop(struct usb_osal_timer *timer)
{
    UINT32 timer_id = usb_osal_liteos_id(timer->timer);

    LOS_SwtmrStop(timer_id);
}

size_t usb_osal_enter_critical_section(void)
{
    return LOS_IntLock();
}

void usb_osal_leave_critical_section(size_t flag)
{
    LOS_IntRestore(flag);
}

void usb_osal_msleep(uint32_t delay)
{
    LOS_Msleep(delay);
}

void *usb_osal_malloc(size_t size)
{
    return LOS_MemAlloc((VOID *)OS_SYS_MEM_ADDR, size);
}

void usb_osal_free(void *ptr)
{
    if (ptr != NULL) {
        LOS_MemFree((VOID *)OS_SYS_MEM_ADDR, ptr);
    }
}
