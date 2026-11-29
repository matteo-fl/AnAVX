#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct OsMappedFile {
	const char* data;
	size_t size;
	uintptr_t _handle1;
	uintptr_t _handle2;
} OsMappedFile;

void* os_reserve(size_t size);
int   os_commit(void* ptr, size_t size);
int   os_release(void* ptr, size_t size);

void   os_write_stdout(const char* data, size_t size);
size_t os_read_stdin(char* buffer, size_t capacity);
void   os_pause(void);

int  os_map_file_readonly(OsMappedFile* out_file, const char* path);
void os_unmap_file(OsMappedFile* file);
void os_prefetch_memory(const void* ptr, size_t size);

void     os_init(void);
void     os_exit(int code);
uint64_t os_time_ns(void);
void     os_prefetch_memory(const void* ptr, size_t size);

size_t os_get_arg1(char* out_buf, size_t capacity);
