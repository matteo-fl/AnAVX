#include <intrin.h> 
#include "console_io.h"

void Pause() {
	os_pause();
}


void PrintInt(int64_t value) {
	char buffer[64] = { 0 };
	string8 str = String8FromInt(buffer, sizeof(buffer), value);
	os_write_stdout(str.data, str.size);
}


string8 InputString8(Arena* arena) {
	string8 result = { 0 };
	if (!arena) return result;

		size_t max_bytes = 4096 * 4 + 1;
	size_t start_used = arena->_used;

	char* buf = ArenaPushArray(arena, char, max_bytes);
	if (!buf) return result;

	size_t bytes_read = os_read_stdin(buf, max_bytes - 1);

		while (bytes_read > 0 && (buf[bytes_read - 1] == '\r' || buf[bytes_read - 1] == '\n')) {
		bytes_read--;
	}

	buf[bytes_read] = '\0';
	result.data = buf;
	result.size = bytes_read;

		arena->_used = start_used + ALIGN_UP(bytes_read + 1, 32);

	return result;
}

void PrintString8(string8 str) {
	if (str.size == 0 || !str.data) return;
	os_write_stdout(str.data, str.size);
}