#!/bin/bash
# MiniOS Level 9 build script
set -e

CFLAGS="-m32 -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-builtin -nostdlib -fno-asynchronous-unwind-tables -fno-omit-frame-pointer -O0 -Wall"

C_FILES="kernel process memory scheduler filesystem idt pic timer keyboard display disk serial syscall programs syscall_demo"

# Kernel lives at 0x10000; .bss starts at 0x40000 (see linker.ld)
MAX_SECTORS=380

echo "== Cleaning =="
rm -f *.o kernel.elf kernel.bin boot.bin os-image.bin

echo "== Assembling kernel assembly files =="
nasm -f elf32 kernel_entry.asm -o kernel_entry.o
nasm -f elf32 isr.asm          -o isr.o
nasm -f elf32 keyboard.asm     -o keyboard_asm.o

echo "== Compiling C files =="
OBJS=""
for f in $C_FILES; do
    gcc $CFLAGS -c $f.c -o $f.o
    OBJS="$OBJS $f.o"
done

echo "== Linking (kernel_entry.o must be first) =="
ld -m elf_i386 -z noexecstack --no-warn-rwx-segments -T linker.ld -o kernel.elf \
    kernel_entry.o $OBJS isr.o keyboard_asm.o

echo "== Making raw binary =="
objcopy -O binary kernel.elf kernel.bin

SIZE=$(stat -c %s kernel.bin)
SECTORS=$(( (SIZE + 511) / 512 ))
echo "kernel.bin: $SIZE bytes = $SECTORS sectors"
if [ "$SECTORS" -gt "$MAX_SECTORS" ]; then
    echo "ERROR: kernel is bigger than $MAX_SECTORS sectors (it would run into .bss at 0x40000)."
    exit 1
fi

# Pad the kernel to whole sectors: the bootloader reads whole sectors,
# and newer QEMU versions refuse to read past the end of the image.
truncate -s $(( SECTORS * 512 )) kernel.bin

echo "== Assembling bootloader (loads exactly $SECTORS sectors) =="
nasm -f bin -DKERNEL_SECTORS=$SECTORS boot.asm -o boot.bin

echo "== Creating disk image =="
cat boot.bin kernel.bin > os-image.bin

echo "Build OK -> os-image.bin ($(stat -c %s os-image.bin) bytes)"
