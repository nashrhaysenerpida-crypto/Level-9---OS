#!/bin/bash
# Normal run. Serial output goes to serial.log.
qemu-system-i386 \
  -drive file=os-image.bin,format=raw,if=ide \
  -m 128 \
  -serial file:serial.log \
  -no-reboot -no-shutdown
