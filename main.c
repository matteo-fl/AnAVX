#include <immintrin.h>
#include "platform.h"
#include "arena.h"
#include "string8.h"
#include "console_io.h"
#include "anagram_engine.h"
#include "file_mapping.h"


int main(void) {
	os_init();

	Arena arena;
	if (!ArenaInit(&arena, 512ULL * 1024 * 1024)) {
		os_exit(1);
	}

	char path_buf[4096];
	const char* dict_path = "russian.txt";

	if (os_get_arg1(path_buf, sizeof(path_buf)) > 0) {
		dict_path = path_buf;
	}
	else {
		PrintString8(STR8("Введите путь к словарю (нажмите Enter для russian.txt): "));
		string8 input_path = InputString8(&arena);

		while (input_path.size > 0 && (input_path.data[0] == ' ' || input_path.data[0] == '"')) {
			input_path.data++;
			input_path.size--;
		}
		while (input_path.size > 0 && (input_path.data[input_path.size - 1] == ' ' || input_path.data[input_path.size - 1] == '"')) {
			input_path.size--;
		}

		if (input_path.size > 0 && input_path.size < sizeof(path_buf)) {
			for (size_t i = 0; i < input_path.size; i++) {
				path_buf[i] = input_path.data[i];
			}
			path_buf[input_path.size] = '\0';
			dict_path = path_buf;
		}
	}

	DictFile dfile;
	if (Map_OpenDictFile(&dfile, dict_path)) {

		os_prefetch_memory(dfile.data, dfile.size);

		uint64_t t_start = os_time_ns();

		const size_t MAX_WORDS = 1500000;
		WordDatabase db = { 0 };
		db.masks = ArenaPushArray(&arena, uint32_t, MAX_WORDS);
		db.freqs = ArenaPushArray(&arena, LetterFreqVector, MAX_WORDS);
		db.length_chars = ArenaPushArray(&arena, uint8_t, MAX_WORDS);
		db.utf8_ptrs = ArenaPushArray(&arena, const char*, MAX_WORDS);
		db.length_bytes = ArenaPushArray(&arena, uint16_t, MAX_WORDS);

		if (!db.masks || !db.freqs || !db.length_chars || !db.utf8_ptrs || !db.length_bytes) {
			Map_CloseDictFile(&dfile);
			ArenaDestroy(&arena);
			os_exit(1);
		}

		size_t word_cnt = 0;
		const unsigned char* scan = (const unsigned char*)dfile.data;
		const unsigned char* file_end = scan + dfile.size;
		__m256i v_zero = _mm256_setzero_si256();

		while (scan < file_end && word_cnt < MAX_WORDS) {
			while (scan < file_end && (*scan == '\n' || *scan == '\r')) {
				scan++;
			}
			if (scan >= file_end) {
				break;
			}

			const unsigned char* line_start = scan;
			uint8_t* target_counts = db.freqs[word_cnt].counts;
			_mm256_store_si256((__m256i*)target_counts, v_zero);

			uint32_t local_mask = 0;
			uint8_t char_cnt = 0;
			int is_word_valid = 1;

			while (scan < file_end && *scan != '\n' && *scan != '\r') {
				if (is_word_valid && (scan + 1 < file_end)) {
					size_t step = 1;
					unsigned char idx = FastRuIndex(scan, &step);
					if (idx != 255) {
						local_mask |= (1U << idx);
						target_counts[idx]++;
						char_cnt++;
						scan += step;
						continue;
					}
				}
				is_word_valid = 0;
				scan++;
			}

			if (is_word_valid && char_cnt > 0) {
				db.masks[word_cnt] = local_mask;
				db.length_chars[word_cnt] = char_cnt;
				db.utf8_ptrs[word_cnt] = (const char*)line_start;
				db.length_bytes[word_cnt] = (uint16_t)(scan - line_start);
				word_cnt++;
			}
		}
		db.word_count = word_cnt;

		uint64_t t_end = os_time_ns();
		uint64_t parse_ns = t_end - t_start;

		PrintString8(STR8("\nСловарь загружен. Обработано слов: "));
		PrintInt((int64_t)word_cnt);
		PrintString8(STR8("\nВремя парсинга словаря: "));
		PrintInt((int64_t)parse_ns);
		PrintString8(STR8(" нс ("));
		PrintInt((int64_t)(parse_ns / 1000000));
		PrintString8(STR8(" мс)\n\n"));

		ArenaMarker runtime_start = ArenaGetMarker(&arena);

		while (1) {
			PrintString8(STR8("Введите слово для поиска анаграмм (Enter для выхода): "));
			string8 user_input = InputString8(&arena);

			if (user_input.size == 0) {
				break;
			}

			unsigned int q_mask = 0;
			LetterFreqVector q_freq = { 0 };
			unsigned char q_char_cnt = 0;

			Anagram_BuildQuery(&user_input, &q_mask, &q_freq, &q_char_cnt);

			PrintString8(STR8("\nРезультаты поиска:\n"));

			uint64_t s_start = os_time_ns();

			AnagramResult res = Anagram_Search(&db, q_mask, &q_freq, q_char_cnt, &arena);

			uint64_t s_end = os_time_ns();
			uint64_t search_ns = s_end - s_start;

			for (size_t i = 0; i < res.count; i++) {
				PrintString8(res.words[i]);
				PrintString8(STR8("\n"));
			}

			PrintString8(STR8("----------------------------------------\n"));
			PrintString8(STR8("Время работы AVX2: "));
			PrintInt((int64_t)search_ns);
			PrintString8(STR8(" нс ("));
			PrintInt((int64_t)(search_ns / 1000));
			PrintString8(STR8(" мкс)\n\n"));

			ArenaResetToMarker(&arena, runtime_start);
		}

		Map_CloseDictFile(&dfile);
	}
	else {
		PrintString8(STR8("\nОшибка: не удалось открыть файл словаря!\n"));
	}

	Pause();
	ArenaDestroy(&arena);
	os_exit(0);
	return 0;
}
