# Define compiler and flags
CC = gcc
CFLAGS = -m32 -Wall -g
ASM = nasm
ASMFLAGS = -f elf32
LD = ld
# Note: linking_script must exist in the directory
LDFLAGS = -m elf_i386 -T linking_script -dynamic-linker /lib/ld-linux.so.2 -L/usr/lib32

# Objects
OBJS = loader.o startup.o start.o

# Targets
all: loader

loader: $(OBJS)
	$(LD) $(LDFLAGS) -o loader $(OBJS) -lc

loader.o: loader.c
	$(CC) $(CFLAGS) -c loader.c -o loader.o

# Startup helpers (Assembly)
start.o: start.s
	$(ASM) $(ASMFLAGS) start.s -o start.o

startup.o: startup.s
	$(ASM) $(ASMFLAGS) startup.s -o startup.o

# Clean
clean:
	rm -f *.o loader