#!/bin/bash
# Debug run: logs every interrupt / CPU reset to qemu.log (log gets BIG).
qemu-system-i386 \
  -drive file=os-image.bin,format=raw,if=ide \
  -m 128 \
  -serial file:serial.log \
  -no-reboot -no-shutdown \
  -d int,cpu_reset -D qemu.log
