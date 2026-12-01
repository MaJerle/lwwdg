#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lwwdg/lwwdg.h"

#define TEST_RUN(cond)                                                                                                 \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("Test failed on the line %u\r\n", (unsigned)__LINE__);                                              \
            return -1;                                                                                                 \
        }                                                                                                              \
    } while (0)

uint32_t test_tick;
int test_lock_depth;

static const char* printed[8];
static size_t printed_cnt;
static int printed_while_locked;

void
test_name_err_debug(const char* name) {
    if (test_lock_depth != 0) {
        printed_while_locked = 1;
    }
    if (printed_cnt < sizeof(printed) / sizeof(printed[0])) {
        printed[printed_cnt++] = name;
    }
}

static void
printed_reset(void) {
    printed_cnt = 0;
    printed_while_locked = 0;
}

static int
printed_has(const char* name) {
    for (size_t i = 0; i < printed_cnt; ++i) {
        if (strcmp(printed[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static int
test_add_remove(void) {
    static lwwdg_wdg_t wdg1, wdg2, wdg3;

    test_tick = 0;
    TEST_RUN(lwwdg_init());

    TEST_RUN(lwwdg_add(&wdg1, 1000));
    TEST_RUN(!lwwdg_add(&wdg1, 1000));
    TEST_RUN(!lwwdg_add(&wdg1, 0));
    TEST_RUN(!lwwdg_add(NULL, 1000));
    TEST_RUN(lwwdg_add(&wdg2, 1000));
    TEST_RUN(lwwdg_add(&wdg3, 1000));

    TEST_RUN(lwwdg_remove(&wdg1));
    TEST_RUN(!lwwdg_remove(&wdg1));
    TEST_RUN(lwwdg_remove(&wdg2));
    TEST_RUN(lwwdg_remove(&wdg3));
    TEST_RUN(test_lock_depth == 0);
    return 0;
}

static int
test_expire_and_latch(void) {
    static lwwdg_wdg_t wa, wb, wc;

    test_tick = 0;
    printed_reset();
    TEST_RUN(lwwdg_init());
    TEST_RUN(lwwdg_add_ex(&wa, 100, "a"));
    TEST_RUN(lwwdg_add_ex(&wb, 100, "b"));
    TEST_RUN(lwwdg_add(&wc, 1000)); /* Unnamed */

    /* Boundary: exactly timeout is still OK */
    test_tick = 100;
    TEST_RUN(lwwdg_process());
    TEST_RUN(lwwdg_reload(&wa));

    /* wb expires, wa was reloaded at 100 */
    test_tick = 101;
    TEST_RUN(!lwwdg_process());
    TEST_RUN(printed_cnt == 1 && printed_has("b"));
    TEST_RUN(!printed_while_locked);

    /* Latched: no new prints, reload of expired refused, remove of expired refused */
    TEST_RUN(!lwwdg_process());
    TEST_RUN(printed_cnt == 1);
    TEST_RUN(!lwwdg_reload(&wb));
    TEST_RUN(!lwwdg_remove(&wb));
    TEST_RUN(lwwdg_remove(&wa)); /* Healthy one can still be removed */

    /* Unnamed watchdog expires too; print_expired lists both outside the lock */
    test_tick = 2000;
    printed_reset();
    lwwdg_print_expired();
    TEST_RUN(printed_cnt == 2 && printed_has("b") && printed_has("<unnamed>"));
    TEST_RUN(!printed_while_locked);

    /* Re-init resets the latch */
    TEST_RUN(lwwdg_init());
    TEST_RUN(lwwdg_process());
    TEST_RUN(test_lock_depth == 0);
    return 0;
}

static int
test_sticky_over_wrap(void) {
    static lwwdg_wdg_t w;

    test_tick = 0xFFFFFF00UL; /* Close to wrap */
    TEST_RUN(lwwdg_init());
    TEST_RUN(lwwdg_add_ex(&w, 0x200, "w"));

    /* Crosses the 32-bit wrap, still within timeout */
    test_tick = 0x00000050UL;
    TEST_RUN(lwwdg_reload(&w));

    /* Expire it */
    test_tick += 0x201;
    TEST_RUN(!lwwdg_reload(&w));

    /* Time difference wraps back to "small" - must stay expired */
    test_tick = 0x00000050UL + 0x10;
    TEST_RUN(!lwwdg_reload(&w));
    TEST_RUN(!lwwdg_remove(&w));
    TEST_RUN(!lwwdg_process());

    /* Re-adding after re-init clears the sticky flag */
    TEST_RUN(lwwdg_init());
    TEST_RUN(lwwdg_add(&w, 100));
    TEST_RUN(lwwdg_reload(&w));
    TEST_RUN(lwwdg_process());
    return 0;
}

int
test_run(void) {
    printf("Test started\r\n");
    TEST_RUN(test_add_remove() == 0);
    TEST_RUN(test_expire_and_latch() == 0);
    TEST_RUN(test_sticky_over_wrap() == 0);
    printf("Test completed\r\n");
    return 0;
}
