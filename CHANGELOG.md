# Changelog

## Develop

- Rework library CMake with removed INTERFACE type
- Fix the platformio library package description
- Add `GCC-Debug` CMake preset for a portable, OS-independent build
- Call `LWWDG_CFG_WDG_NAME_ERR_DEBUG` outside of the critical section
- `lwwdg_init` now resets the latched failure status
- Add `lwwdg_add_ex` to add watchdog and set its name atomically; `lwwdg_add` resets name to `NULL`
- Pass `"<unnamed>"` to the debug macro when watchdog has no name
- `lwwdg_remove` refuses to remove an expired watchdog
- Expired state is sticky per watchdog (survives 32-bit time wrap)
- `lwwdg_set_name` and `lwwdg_print_expired` are always defined (no-op when names are disabled)
- Read time inside the critical section in `lwwdg_reload` and `lwwdg_add`
- Fix default Cortex-M critical section lock: `__disable_IRQ` -> `__disable_irq`

## v1.1.2

- Fix race condition in `lwwdg_process` function

## v1.1.1

- Fix wrong time check

## v1.1.0

- Print error message only on one trial
- Add print option to list all expired watchdogs

## v1.0.0

- Added option to remove wdg from the list
- Added option to set watchdog name and print its name on error

## v0.0.1

- First version
****