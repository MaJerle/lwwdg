/**
 * \file            lwwdg.c
 * \brief           LwWDG main file
 */

/*
 * Copyright (c) 2026 Tilen MAJERLE
 *
 * Permission is hereby granted, free of charge, to any person
 * obtaining a copy of this software and associated documentation
 * files (the "Software"), to deal in the Software without restriction,
 * including without limitation the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE
 * AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
 * HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 *
 * This file is part of LWWDG - Lightweight watchdog for RTOS in embedded systems.
 *
 * Author:          Tilen MAJERLE <tilen@majerle.eu>
 * Version:         v1.1.2
 */
#include <stdint.h>
#include <string.h>
#include "lwwdg/lwwdg.h"

/* Check if WDG did expire */
#define WDG_IS_EXPIRED(_wdg_, _time_) (((_time_) - (_wdg_)->last_reload_time) > (_wdg_)->timeout)

/* Pointer to first watchdog entry */
static lwwdg_wdg_t* volatile wdgs;

/* Latched failure status, cleared only by \ref lwwdg_init */
static volatile uint8_t failed;

/**
 * \brief           Check if watchdog expired and latch the status in the watchdog itself
 *
 * Once expired, watchdog stays expired, even if time difference wraps around.
 *
 * \note            Must be called with critical section locked
 * \param[in]       wdg: Watchdog instance
 * \param[in]       time_curr: Current time
 * \return          `1` if expired, `0` otherwise
 */
static uint8_t
prv_check_expired(lwwdg_wdg_t* wdg, uint32_t time_curr) {
    if (!wdg->expired && WDG_IS_EXPIRED(wdg, time_curr)) {
        wdg->expired = 1;
    }
    return wdg->expired;
}

#if LWWDG_CFG_ENABLE_WDG_NAME

/**
 * \brief           Print names of all expired watchdogs.
 *
 * Debug macro is called outside the critical section, as it is typically
 * a slow (or even blocking) operation, such as `printf`.
 *
 * Iteration is safe, because expired watchdogs cannot be removed from the list
 * (see \ref lwwdg_remove), thus every expired entry is a stable point
 * to continue the iteration from, after the lock was released.
 * New entries are added only to the beginning of the list, and don't affect the iteration.
 */
static void
prv_print_expired(void) {
    LWWDG_CRITICAL_SECTION_DEFINE;
    lwwdg_wdg_t* wdg = NULL;
    const char* name = NULL;
    uint8_t first = 1;

    /* Each lock/unlock pair is in the same block, to support block-style critical section macros */
    do {
        LWWDG_CRITICAL_SECTION_LOCK();
        uint32_t time_curr = LWWDG_GET_TIME();
        wdg = first ? wdgs : wdg->next; /* Previous entry is still on the list, as it is expired */
        first = 0;
        while (wdg != NULL && !prv_check_expired(wdg, time_curr)) {
            wdg = wdg->next;
        }
        if (wdg != NULL) {
            name = wdg->name != NULL ? wdg->name : "<unnamed>";
        }
        LWWDG_CRITICAL_SECTION_UNLOCK();

        if (wdg != NULL) {
            LWWDG_CFG_WDG_NAME_ERR_DEBUG(name);
        }
    } while (wdg != NULL);
}

#endif /* LWWDG_CFG_ENABLE_WDG_NAME */

/**
 * \brief           Initialize watchdog module
 *
 * Clears the list of watchdogs and resets the latched failure status
 *
 * \return          `1` on success, `0` otherwise
 */
uint8_t
lwwdg_init(void) {
    LWWDG_CRITICAL_SECTION_DEFINE;

    LWWDG_CRITICAL_SECTION_LOCK();
    wdgs = NULL;
    failed = 0;
    LWWDG_CRITICAL_SECTION_UNLOCK();
    return 1;
}

/**
 * \brief           Add new watchdog timer instance to internal linked list,
 *                  and set its name in the same atomic step.
 *
 * \param           wdg: Watchdog handle. Must stay valid while on the list
 * \param           timeout: Max allowed timeout in milliseconds
 * \param           name: Pointer to constant string with watchdog name, or `NULL`.
 *                      String is not copied, only pointer is kept.
 *                      Ignored when \ref LWWDG_CFG_ENABLE_WDG_NAME is disabled
 * \return          `1` on success, `0` otherwise
 */
uint8_t
lwwdg_add_ex(lwwdg_wdg_t* wdg, uint32_t timeout, const char* name) {
    LWWDG_CRITICAL_SECTION_DEFINE;
    uint8_t ret = 1;

    if (wdg == NULL || timeout == 0) {
        return 0;
    }

    LWWDG_CRITICAL_SECTION_LOCK();
    /* Check if already on a list -> we don't want that */
    for (lwwdg_wdg_t* w_dg = wdgs; w_dg != NULL; w_dg = w_dg->next) {
        if (w_dg == wdg) {
            ret = 0;
            break;
        }
    }
    if (ret) {
        wdg->timeout = timeout;
        wdg->last_reload_time = LWWDG_GET_TIME();
        wdg->expired = 0;
#if LWWDG_CFG_ENABLE_WDG_NAME
        wdg->name = name;
#else  /* LWWDG_CFG_ENABLE_WDG_NAME */
        (void)name;
#endif /* LWWDG_CFG_ENABLE_WDG_NAME */

        /* Add to beginning of a list */
        wdg->next = wdgs;
        wdgs = wdg;
    }
    LWWDG_CRITICAL_SECTION_UNLOCK();
    return ret;
}

/**
 * \brief           Add new watchdog timer instance to internal linked list.
 *
 * Watchdog name is reset to `NULL`. Use \ref lwwdg_add_ex to set it atomically,
 * or \ref lwwdg_set_name after this call.
 *
 * \param           wdg: Watchdog handle. Must stay valid while on the list
 * \param           timeout: Max allowed timeout in milliseconds
 * \return          `1` on success, `0` otherwise
 */
uint8_t
lwwdg_add(lwwdg_wdg_t* wdg, uint32_t timeout) {
    return lwwdg_add_ex(wdg, timeout, NULL);
}

/**
 * \brief           Set the watchdog name for debug reasons.
 *
 * \note            Has no effect when \ref LWWDG_CFG_ENABLE_WDG_NAME is disabled.
 *                  Name is reset by \ref lwwdg_add, hence call this function after it,
 *                  or use \ref lwwdg_add_ex instead
 *
 * \param           wdg: Watchdog instance
 * \param           name: Pointer to the constant string for the name.
 *                      String is not copied, rather only pointer is set
 */
void
lwwdg_set_name(lwwdg_wdg_t* wdg, const char* name) {
#if LWWDG_CFG_ENABLE_WDG_NAME
    wdg->name = name;
#else  /* LWWDG_CFG_ENABLE_WDG_NAME */
    (void)wdg;
    (void)name;
#endif /* LWWDG_CFG_ENABLE_WDG_NAME */
}

/**
 * \brief           Print all expired watchdogs
 *
 * \ref LWWDG_CFG_WDG_NAME_ERR_DEBUG is called outside of the critical section.
 *
 * \note            Has no effect when \ref LWWDG_CFG_ENABLE_WDG_NAME is disabled
 */
void
lwwdg_print_expired(void) {
#if LWWDG_CFG_ENABLE_WDG_NAME
    prv_print_expired();
#endif /* LWWDG_CFG_ENABLE_WDG_NAME */
}

/**
 * \brief           Remove watchdog from the list
 *
 * This function is typically used if a task
 * is killed by the scheduler. A user must manually
 * call the function and can later clean wdg memory
 *
 * \note            Expired watchdog cannot be removed. This prevents
 *                  hiding a failed task by removing its watchdog
 *
 * \param           wdg: Watchdog handle to remove from list
 * \return          `1` if removed, `0` if not on the list or already expired
 */
uint8_t
lwwdg_remove(lwwdg_wdg_t* wdg) {
    LWWDG_CRITICAL_SECTION_DEFINE;
    lwwdg_wdg_t* volatile* ind;
    uint8_t ret = 0;

    LWWDG_CRITICAL_SECTION_LOCK();
    /* Check if watchdog exists on a list */
    ind = &wdgs; /* Get address of the first entry */
    while (*ind != NULL && *ind != wdg) {
        ind = &(*ind)->next;
    }

    /* Remove only if on the list and not expired */
    if (*ind != NULL && !prv_check_expired(wdg, LWWDG_GET_TIME())) {
        *ind = wdg->next; /* Remove entry from the list */
        ret = 1;
    }
    LWWDG_CRITICAL_SECTION_UNLOCK();

    return ret;
}

/**
 * \brief           Reload thread watchdog
 *
 * \note            Reload will not be successful, if there was a timeout before.
 *                  This will ensure that main thread won't reload hardware watchdog,
 *                  resulting system to reset
 *
 * \param           wdg: Watchdog handle to reload
 * \return          `1` on success, `0` otherwise
 */
uint8_t
lwwdg_reload(lwwdg_wdg_t* wdg) {
    LWWDG_CRITICAL_SECTION_DEFINE;
    uint8_t ret = 0;
    uint32_t time_curr;

    LWWDG_CRITICAL_SECTION_LOCK();
    time_curr = LWWDG_GET_TIME();
    if (!prv_check_expired(wdg, time_curr)) {
        wdg->last_reload_time = time_curr;
        ret = 1;
    }
    LWWDG_CRITICAL_SECTION_UNLOCK();
    return ret;
}

/**
 * \brief           Process and check system timers
 *
 * Function will check all timers and will return OK,
 * if all timers are within max timeout state.
 *
 * Failure is latched and can only be cleared by \ref lwwdg_init.
 * On first failure, names of expired watchdogs are printed
 * (if \ref LWWDG_CFG_ENABLE_WDG_NAME is enabled), outside of critical section.
 *
 * \return          `1` if hardware watchdog can be reset,
 *                      `0` if at least one timer hasn't been reloaded
 *                      within maximum timeout
 */
uint8_t
lwwdg_process(void) {
    LWWDG_CRITICAL_SECTION_DEFINE;
    uint8_t newly_failed = 0;
    uint32_t time_curr;

    if (failed) {
        return 0;
    }

    LWWDG_CRITICAL_SECTION_LOCK();
    time_curr = LWWDG_GET_TIME();
    for (lwwdg_wdg_t* wdg = wdgs; wdg != NULL; wdg = wdg->next) {
        if (prv_check_expired(wdg, time_curr)) {
            newly_failed = 1;
        }
    }
    if (newly_failed) {
        failed = 1;
    }
    LWWDG_CRITICAL_SECTION_UNLOCK();

#if LWWDG_CFG_ENABLE_WDG_NAME
    if (newly_failed) {
        prv_print_expired();
    }
#endif /* LWWDG_CFG_ENABLE_WDG_NAME */
    return !newly_failed;
}
