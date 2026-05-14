# 统一工具链前缀（选一种即可，推荐用riscv64-linux-gnu-）
# CROSS_COMPILE = riscv64-unknown-elf-
CROSS_COMPILE = riscv64-linux-gnu-

CC      = $(CROSS_COMPILE)gcc
LD      = $(CROSS_COMPILE)ld
OBJDUMP = $(CROSS_COMPILE)objdump
OBJCOPY = $(CROSS_COMPILE)objcopy  # 修复这里：移除错误的$(OBJCOPY)前缀

# 编译选项：添加头文件搜索路径（include/ 和 kernel/）
CFLAGS = -march=rv64gc -mabi=lp64d -ffreestanding -nostdlib -I./include -I./kernel

LDFLAGS = -nostdlib -static -N -T kernel/kernel.ld

# 内核源文件 - 添加新的文件系统源文件
SRCS = kernel/entry.S kernel/kernelvec.S kernel/swtch.S kernel/main.c kernel/uart.c kernel/console.c kernel/printf.c \
       kernel/vm.c kernel/kalloc.c kernel/string.c kernel/test.c kernel/tests.c \
       kernel/trap.c kernel/sbi.c kernel/proc.c kernel/syscall.c kernel/test_syscall.c kernel/elf.c \
       kernel/hello_elf.c \
       kernel/bio.c kernel/fs.c kernel/log.c kernel/file.c kernel/test_fs.c# 新添加的文件系统源文件
OBJS = $(SRCS:.c=.o)
OBJS := $(OBJS:.S=.o)

# 内核目标文件
KERNEL_ELF = kernel/kernel.elf
KERNEL_BIN = kernel/kernel.bin

# 用户态程序编译选项
USER_CFLAGS = -march=rv64gc -mabi=lp64 \
              -mcmodel=medany -fno-pic \
              -O2 -g -Wall -Wextra \
              -fno-builtin -ffreestanding -fno-exceptions \
              -Iinclude -Iuser -Ikernel  # 增加kernel头文件路径

USER_LDFLAGS = -nostdlib -static -N -T user/user.ld

# 用户态程序源文件（已移除hello.c）
USER_SRCS = user/entry.S user/usys.S user/ulib.c user/test_syscall.c user/errno.c
USER_OBJS = $(USER_SRCS:.c=.o)
USER_OBJS := $(USER_OBJS:.S=.o)

# 用户态程序目标（修改为目标文件名test_syscall）
USER_ELF = user/test_syscall.elf
USER_BIN = user/test_syscall.bin

# 默认目标：编译内核和用户程序
all: $(KERNEL_ELF) $(KERNEL_BIN) user

# 内核编译
$(KERNEL_ELF): $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

$(KERNEL_BIN): $(KERNEL_ELF)
	$(OBJCOPY) -O binary $< $@

# 用户态程序编译
user: $(USER_ELF) $(USER_BIN)

$(USER_ELF): $(USER_OBJS)
	$(LD) $(USER_LDFLAGS) -o $@ $^

$(USER_BIN): $(USER_ELF)
	$(OBJCOPY) -O binary $< $@

# 编译规则
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

%.o: %.S
	$(CC) $(CFLAGS) -c -o $@ $<

# 用户态程序特殊编译规则
user/%.o: user/%.c
	$(CC) $(USER_CFLAGS) -c -o $@ $<

user/%.o: user/%.S
	$(CC) $(USER_CFLAGS) -c -o $@ $<

# QEMU运行
qemu: $(KERNEL_BIN) $(USER_BIN)
	@echo "Starting QEMU with kernel and user program..."
	qemu-system-riscv64 -machine virt -nographic -kernel $(KERNEL_BIN)

qemu-gdb: $(KERNEL_BIN)
	qemu-system-riscv64 -machine virt -nographic -kernel $(KERNEL_BIN) -s -S

# 单独编译内核（不编译用户程序）
kernel: $(KERNEL_ELF) $(KERNEL_BIN)

# 单独编译用户程序
user-only: $(USER_ELF) $(USER_BIN)

# 清理
clean:
	rm -f $(OBJS) $(KERNEL_ELF) $(KERNEL_BIN)
	rm -f $(USER_OBJS) $(USER_ELF) $(USER_BIN)
	rm -f kernel/bio.o kernel/fs.o kernel/log.o kernel/file.o  # 添加清理新的目标文件
	@echo "Cleaned all build files"

# 深度清理（包括中间文件）
distclean: clean
	rm -f *~ core
	find . -name "*.o" -delete
	find . -name "*.elf" -delete
	find . -name "*.bin" -delete
	@echo "Deep cleaned project"

# 查看帮助
help:
	@echo "可用命令:"
	@echo "  make all       - 编译内核和用户程序（默认）"
	@echo "  make kernel    - 只编译内核"
	@echo "  make user      - 只编译用户程序"
	@echo "  make qemu      - 在QEMU中运行内核"
	@echo "  make qemu-gdb  - 在QEMU中运行内核并等待GDB连接"
	@echo "  make clean     - 清理编译文件"
	@echo "  make distclean - 深度清理"
	@echo "  make help      - 显示此帮助信息"

# 伪目标声明
.PHONY: all clean distclean qemu qemu-gdb kernel user user-only help