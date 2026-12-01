/**
 * \file            lwwdg_opts.h
 * \brief           LwWDG portable test options
 */
#ifndef LWWDG_OPTS_HDR_H
#define LWWDG_OPTS_HDR_H

#include <stdint.h>

/* Fake tick, fully controlled by the test */
extern uint32_t test_tick;
#define LWWDG_GET_TIME() test_tick

/* Lock tracking: test verifies debug print is not called while locked */
extern int test_lock_depth;
#define LWWDG_CRITICAL_SECTION_DEFINE
#define LWWDG_CRITICAL_SECTION_LOCK()   (++test_lock_depth)
#define LWWDG_CRITICAL_SECTION_UNLOCK() (--test_lock_depth)

/* Capture names of expired watchdogs */
void test_name_err_debug(const char* name);
#define LWWDG_CFG_ENABLE_WDG_NAME           1
#define LWWDG_CFG_WDG_NAME_ERR_DEBUG(_name_) test_name_err_debug(_name_)

#endif /* LWWDG_OPTS_HDR_H */
