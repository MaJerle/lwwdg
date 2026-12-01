# LwWDG — Lightweight software watchdog for embedded systems

[![Build & Test](https://github.com/MaJerle/lwwdg/actions/workflows/build-and-test.yml/badge.svg?branch=develop)](https://github.com/MaJerle/lwwdg/actions/workflows/build-and-test.yml)
[![Release](https://img.shields.io/github/v/release/MaJerle/lwwdg)](https://github.com/MaJerle/lwwdg/releases)
[![PlatformIO Registry](https://badges.registry.platformio.org/packages/majerle/library/LwWDG.svg)](https://registry.platformio.org/libraries/majerle/LwWDG)
[![License: MIT](https://img.shields.io/github/license/MaJerle/lwwdg)](LICENSE)
[![Documentation](https://img.shields.io/badge/docs-docs.majerle.eu-blue)](https://docs.majerle.eu/projects/lwwdg/)

LwWDG is a lightweight software watchdog library for embedded systems, written in C11, primarily targeting operating systems.
A microcontroller has a single hardware watchdog, but an RTOS application has many threads. LwWDG gives each thread its own
software watchdog with its own timeout, and the hardware watchdog is only reloaded while all of them are reloaded in time.
If one thread hangs, the hardware watchdog resets the system, and the failed watchdog can be reported by name.

**[📖 Documentation](https://docs.majerle.eu/projects/lwwdg/)** · **[Changelog](CHANGELOG.md)** · **[Releases](https://github.com/MaJerle/lwwdg/releases)**

## Features

- Written in C (C11), compatible with `stdint.h` data types
- Supervises multiple independent watchdogs, each with its own timeout, tracked in a linked list
- Watchdogs can be added or removed at runtime with `lwwdg_add` and `lwwdg_remove`
- Single `lwwdg_process` call checks all registered watchdogs to decide whether the hardware watchdog can be kicked
- Optional named watchdogs with a debug callback fired once when a watchdog expires
- Function to enumerate all watchdogs currently in an expired state
- Configurable, platform-agnostic critical section macros for thread- and ISR-safe access
- Easy to use - very little platform dependency
- Written with operating systems in mind
- User friendly MIT license

## Quick start

```c
#include "lwwdg/lwwdg.h"

/* Each thread has its own watchdog */
static void
task1(void* arg) {
    static lwwdg_wdg_t wdg;

    /* Must be reloaded at least every 3000 ms. Name is used only when LWWDG_CFG_ENABLE_WDG_NAME is enabled */
    lwwdg_add_ex(&wdg, 3000, "task_1_wdg");
    while (1) {
        /* Do the work... */
        lwwdg_reload(&wdg);
    }
}

/* Main or dedicated watchdog thread */
int
main(void) {
    lwwdg_init();
    /* Create threads... */

    while (1) {
        if (lwwdg_process()) {
            hw_watchdog_reload(); /* All software watchdogs OK, reload your hardware watchdog */
        } else {
            /* At least one thread failed, hardware watchdog will reset the system.
               Expired watchdog names were already printed by lwwdg_process() on first failure */
        }
        sleep_ms(500);
    }
}
```

A complete Win32 example is in [examples/example_win32.c](examples/example_win32.c).

## Configuration

The library needs a millisecond time source and, for thread safety, a critical section. Both are defined in the `lwwdg_opts.h` file.
Copy [lwwdg/src/include/lwwdg/lwwdg_opts_template.h](lwwdg/src/include/lwwdg/lwwdg_opts_template.h) to your project, rename it to `lwwdg_opts.h`,
and set the options listed in [lwwdg_opt.h](lwwdg/src/include/lwwdg/lwwdg_opt.h):

```c
#define LWWDG_GET_TIME()                    sys_get_tick() /* Required: current time in milliseconds */
#define LWWDG_CFG_ENABLE_WDG_NAME           1             /* Optional: named watchdogs */
#define LWWDG_CFG_WDG_NAME_ERR_DEBUG(_wdg_) printf("Watchdog %s failed to reload in time!\r\n", (_wdg_))
```

By default, the critical section disables interrupts on Arm Cortex-M (`PRIMASK`). On other platforms, or to use an RTOS mutex instead,
define `LWWDG_CRITICAL_SECTION_DEFINE`, `LWWDG_CRITICAL_SECTION_LOCK()` and `LWWDG_CRITICAL_SECTION_UNLOCK()`, as in [examples/lwwdg_opts.h](examples/lwwdg_opts.h).
See _Getting started_ in the [documentation](https://docs.majerle.eu/projects/lwwdg/) for details.

## Add to your project

### CMake

```cmake
set(LWWDG_OPTS_FILE ${CMAKE_CURRENT_LIST_DIR}/lwwdg_opts.h) # Required, LWWDG_GET_TIME() must be defined
add_subdirectory(path/to/lwwdg/lwwdg)
target_link_libraries(${PROJECT_NAME} PRIVATE lwwdg)
```

Optional compiler options and definitions can be set with `LWWDG_COMPILE_OPTIONS` and `LWWDG_COMPILE_DEFINITIONS`, see [lwwdg/library.cmake](lwwdg/library.cmake).

### Any other build system

1. Copy the `lwwdg` folder to your project
2. Add `lwwdg/src/include` to the include path
3. Add the source files from `lwwdg/src/lwwdg/` to the build
4. Create `lwwdg_opts.h` in a folder on the include path (see [Configuration](#configuration))

### PlatformIO

LwWDG is available in the [PlatformIO Registry](https://registry.platformio.org/libraries/majerle/LwWDG). Add it to your `platformio.ini`:

```ini
lib_deps =
    majerle/LwWDG
```

## Contribute

Fresh contributions are always welcome. Simple instructions to proceed:

1. Fork Github repository
2. Follow [C style & coding rules](https://github.com/MaJerle/c-code-style) and use `clang-format` to format the code
3. Create a pull request to `develop` branch with new features or bug fixes

Alternatively you may:

1. Report a bug
2. Ask for a feature request

## License

LwWDG is released under the [MIT license](LICENSE).
