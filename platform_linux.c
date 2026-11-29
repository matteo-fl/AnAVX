#include "platform.h"

#define SYS_READ          0
#define SYS_WRITE         1
#define SYS_CLOSE         3
#define SYS_FSTAT         5
#define SYS_MMAP          9
#define SYS_MPROTECT      10
#define SYS_MUNMAP        11
#define SYS_IOCTL         16
#define SYS_MADVISE       28
#define SYS_CLOCK_GETTIME 228
#define SYS_EXIT_GROUP    231
#define SYS_OPENAT        257

#define AT_FDCWD          -100
#define O_RDONLY          0

#define PROT_NONE         0x0
#define PROT_READ         0x1
#define PROT_WRITE        0x2
#define MAP_PRIVATE       0x02
#define MAP_ANONYMOUS     0x20
#define MADV_WILLNEED     3

#define CLOCK_MONOTONIC   1

#define TCGETS            0x5401
#define TCSETS            0x5402
#define ICANON            0x0002
#define ECHO              0x0008

typedef struct LinuxTimespec {
	int64_t tv_sec;
	int64_t tv_nsec;
} LinuxTimespec;

typedef struct LinuxStat {
	uint8_t _pad1;
	int64_t st_size;
	uint8_t _pad2;
} LinuxStat;

typedef struct LinuxTermios {
	uint32_t c_iflag;
	uint32_t c_oflag;
	uint32_t c_cflag;
	uint32_t c_lflag;
	uint8_t  c_line;
	uint8_t  c_cc;
} LinuxTermios;

static inline intptr_t syscall6(intptr_t n, intptr_t a1, intptr_t a2, intptr_t a3, intptr_t a4, intptr_t a5, intptr_t a6) {
	intptr_t ret;
	register intptr_t r10 __asm__("r10") = a4;
	register intptr_t r8  __asm__("r8") = a5;
	register intptr_t r9  __asm__("r9") = a6;
	__asm__ __volatile__(
		"syscall"
		: "=a"(ret)
		: "a"(n), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8), "r"(r9)
		: "rcx", "r11", "memory"
	);
	return ret;
}

static int    g_argc = 0;
static char** g_argv = NULL;

void os_init(void) {
}

void os_exit(int code) {
	syscall6(SYS_EXIT_GROUP, code, 0, 0, 0, 0, 0);
	__builtin_unreachable();
}

size_t os_get_arg1(char* buffer, size_t capacity) {
	if (!buffer || capacity == 0 || g_argc < 2 || !g_argv || !g_argv) {
		return 0;
	}
	const char* arg = g_argv;
	size_t len = 0;
	while (arg[len] != '\0') {
		if (len + 1 >= capacity) {
			return 0;
		}
		buffer[len] = arg[len];
		len++;
	}
	buffer[len] = '\0';
	return len;
}

uint64_t os_time_ns(void) {
	LinuxTimespec ts = { 0 };
	syscall6(SYS_CLOCK_GETTIME, CLOCK_MONOTONIC, (intptr_t)&ts, 0, 0, 0, 0);
	return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

void* os_reserve(size_t size) {
	intptr_t res = syscall6(SYS_MMAP, 0, (intptr_t)size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (res < 0 && res >= -4095) {
		return NULL;
	}
	return (void*)res;
}

int os_commit(void* ptr, size_t size) {
	intptr_t res = syscall6(SYS_MPROTECT, (intptr_t)ptr, (intptr_t)size, PROT_READ | PROT_WRITE, 0, 0, 0);
	return res == 0 ? 0 : 1;
}

int os_release(void* ptr, size_t size) {
	if (!ptr || size == 0) {
		return 1;
	}
	intptr_t res = syscall6(SYS_MUNMAP, (intptr_t)ptr, (intptr_t)size, 0, 0, 0, 0);
	return res == 0 ? 0 : 1;
}

void os_prefetch_memory(const void* ptr, size_t size) {
	if (!ptr || size == 0) {
		return;
	}
	syscall6(SYS_MADVISE, (intptr_t)ptr, (intptr_t)size, MADV_WILLNEED, 0, 0, 0);
}

void os_write_stdout(const char* data, size_t size) {
	if (!data || size == 0) {
		return;
	}
	size_t total_written = 0;
	while (total_written < size) {
		intptr_t written = syscall6(SYS_WRITE, 1, (intptr_t)(data + total_written), (intptr_t)(size - total_written), 0, 0, 0);
		if (written <= 0) {
			break;
		}
		total_written += (size_t)written;
	}
}

size_t os_read_stdin(char* buffer, size_t capacity) {
	if (!buffer || capacity == 0) {
		return 0;
	}
	intptr_t res = syscall6(SYS_READ, 0, (intptr_t)buffer, (intptr_t)capacity, 0, 0, 0);
	return res > 0 ? (size_t)res : 0;
}

void os_pause(void) {
	LinuxTermios old_t, new_t;
	if (syscall6(SYS_IOCTL, 0, TCGETS, (intptr_t)&old_t, 0, 0, 0) < 0) {
		return;
	}
	new_t = old_t;
	new_t.c_lflag &= ~(uint32_t)(ICANON | ECHO);
	new_t.c_cc = 1; 	new_t.c_cc = 0;
	syscall6(SYS_IOCTL, 0, TCSETS, (intptr_t)&new_t, 0, 0, 0);

	char ch = 0;
	syscall6(SYS_READ, 0, (intptr_t)&ch, 1, 0, 0, 0);

	syscall6(SYS_IOCTL, 0, TCSETS, (intptr_t)&old_t, 0, 0, 0);
}

int os_map_file_readonly(OsMappedFile* out_file, const char* path) {
	if (!out_file || !path) {
		return 1;
	}
	*out_file = (OsMappedFile){ 0 };

	intptr_t fd = syscall6(SYS_OPENAT, AT_FDCWD, (intptr_t)path, O_RDONLY, 0, 0, 0);
	if (fd < 0) {
		return 1;
	}

	LinuxStat st;
	if (syscall6(SYS_FSTAT, fd, (intptr_t)&st, 0, 0, 0, 0) < 0 || st.st_size <= 0) {
		syscall6(SYS_CLOSE, fd, 0, 0, 0, 0, 0);
		return 1;
	}

	size_t file_size = (size_t)st.st_size;
	intptr_t addr = syscall6(SYS_MMAP, 0, (intptr_t)file_size, PROT_READ, MAP_PRIVATE, fd, 0);
	syscall6(SYS_CLOSE, fd, 0, 0, 0, 0, 0);

	if (addr < 0 && addr >= -4095) {
		return 1;
	}

	out_file->data = (const char*)addr;
	out_file->size = file_size;
	return 0;
}

void os_unmap_file(OsMappedFile* file) {
	if (!file || !file->data) {
		return;
	}
	syscall6(SYS_MUNMAP, (intptr_t)file->data, (intptr_t)file->size, 0, 0, 0, 0);
	*file = (OsMappedFile){ 0 };
}

extern int main(void);

void _start_c(uintptr_t* sp) {
	g_argc = (int)sp;
	g_argv = (char**)(sp + 1);
	os_exit(main());
}

__asm__(
	".global _start\n"
	"_start:\n"
	"    xor %rbp, %rbp\n"
	"    mov %rsp, %rdi\n"
	"    and $-16, %rsp\n"
	"    call _start_c\n"
);
