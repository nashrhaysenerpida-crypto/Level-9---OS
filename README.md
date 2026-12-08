# MiniOS Level 9 - System Calls (fixed + completed)

Build and run:

    ./build.sh      # needs: nasm, gcc (-m32), ld, objcopy
    ./run.sh        # qemu-system-i386, 128 MB RAM

## What was wrong

| # | Problem | Effect | Fix |
|---|---------|--------|-----|
| 1 | Kernel loaded at 0x1000, but the boot sector runs at 0x7C00. Anything over 27,648 bytes overwrites the bootloader while it is still loading. Level 9 = 28,992 bytes. | Machine freezes at "Booting from Hard Disk..." | Kernel now loads/links at 0x10000 (`boot.asm`, `linker.ld`) |
| 2 | Sector count hard-coded to 57 in `boot.asm`; `build.sh` checked "64". | Any growth silently truncates the kernel | `build.sh` passes the real count: `nasm -DKERNEL_SECTORS=n` |
| 3 | `os-image.bin` not a multiple of 512 bytes | "Disk error" on newer QEMU | `build.sh` pads kernel to whole sectors |
| 4 | "Disk error!" never visible (BX held 0x7C00 -> invalid BIOS video page) | Silent failures | `xor bx,bx` before INT 10h |
| 5 | Only write/read/open/close were dispatched; exit/fork/exec/malloc/free fell into `default: -1` | Slide items 5-9 missing | All implemented (`syscall.c`) |
| 6 | `inttest` ran a bare `int $0x30` with undefined EAX | Could run write()/read() with garbage pointers | Uses `syscall_nop()` |
| 7 | open() gave file descriptors that could not be used for anything | open/close untestable | `write(fd,..)`, `read(fd,..)`, `O_CREATE` |
| 8 | `process_count` never decremented | After 8 create/kill cycles no process could ever be created | Recomputed; PIDs now monotonic |
| 9 | `rm` left open descriptors pointing at freed blocks | Stale fd corrupts another file | Descriptors invalidated on delete |
| 10 | `kill 1` could terminate the shell | Corrupted process table | Protected |
| 11 | No pointer validation in syscalls | NULL/garbage crashes kernel | `pointer_ok()` checks, returns -1 |
| 12 | `sysfdtest` required `touch fdtest.txt` first; banners still said Level 8 | Demo fails on stage | Self-contained; labels updated |

## System call ABI (`int 0x30`)

EAX = number, EBX/ECX/EDX = args, result in EAX.
write(fd,buf,len) read(fd,buf,size) open(name,flags) close(fd) exit(code)
fork() exec(name) malloc(size) free(ptr), plus wait(pid,&status), getpid(), yield()
(wait/yield are needed to make fork/exit observable).

## Demo commands (type in the MiniOS shell)

| Command | Shows |
|---------|-------|
| `sysdemo` | All demos in order, pausing for ENTER, with a final PASS/FAIL report |
| `syswrite` `sysread` `sysfdtest` | write(), read(), open()/close() + file round trip |
| `sysmalloc` `sysfree` | Heap map; first-fit reuse; merging; double-free / bad-pointer rejection |
| `sysfork` | Parent/child, separate copies of a variable, wait() |
| `sysexit` | ZOMBIE state, status code, memory reclaimed, init refuses to exit |
| `sysexec` | Process image replaced (ps shows new name, same PID); failing exec returns -1 |
| `syscalls` | System call table with live counters |
| `systrace on/off` | Prints registers + kernel action for every int 0x30 |
| `heap` | Heap map |

Colours: cyan = syscall layer, yellow = kernel action, blue/magenta = parent/child,
green/red = PASS/FAIL.

## Honest limitations

* Everything runs in ring 0 in one flat address space (as in the original). Pointer
  checks are sanity checks, not user/kernel isolation.
* fork() copies the caller's *stack* (locals become independent) and relocates the
  frame-pointer chain. The heap and globals are shared, not copied. Forked children
  must call exit() (or return, in which case the shell wrapper calls exit(0)).
* exec() runs built-in programs registered in `programs.c` (hello, counter, memtest);
  there is no loader for disk executables yet.
* Scheduling is cooperative: a child runs when its parent calls wait() or yield().
* The keyboard map has no Shift support (unchanged from the original).
