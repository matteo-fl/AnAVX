#include "anagram_engine.h"
#include <immintrin.h>


void Anagram_BuildQuery(
	const string8* input,
	unsigned int* out_mask,
	LetterFreqVector* out_freq,
	unsigned char* out_char_cnt)
{
	*out_mask = 0;
	*out_char_cnt = 0;
	for (size_t i = 0; i < 32; i++) {
		out_freq->counts[i] = 0;
	}

	if (!input || !input->data) return;

	const char* scan = input->data;
	const char* end = input->data + input->size;
	size_t char_size = 0;

	while (scan < end) {
		unsigned char idx = FastRuIndex((const unsigned char*)scan, &char_size);
		if (idx != 255) {
			*out_mask |= (1U << idx);
			out_freq->counts[idx]++;
			(*out_char_cnt)++;
		}
		scan += char_size;
	}
}

AnagramResult Anagram_Search(
	const WordDatabase* db,
	unsigned int query_mask,
	const LetterFreqVector* query_freq,
	unsigned char query_char_cnt,
	Arena* temp_arena)
{
	AnagramResult result = { 0 };
	if (!db || !temp_arena || db->word_count == 0) return result;

	size_t max_results = 4096;
	result.words = ArenaPushArray(temp_arena, string8, max_results);
	if (!result.words) return result;

	__m256i v_qmask = _mm256_set1_epi32((int)query_mask);
	__m256i v_zero = _mm256_setzero_si256();
	__m256i v_qfreq = _mm256_load_si256((const __m256i*)query_freq->counts);

	size_t vec_end = db->word_count & ~(size_t)7;
	size_t i = 0;

	for (; i < vec_end; i += 8) {
		__m256i v_masks = _mm256_load_si256((const __m256i*)(db->masks + i));

		__m256i v_extra_bits = _mm256_andnot_si256(v_qmask, v_masks);
		__m256i v_cmp = _mm256_cmpeq_epi32(v_extra_bits, v_zero);

		uint32_t hit_bits = (uint32_t)_mm256_movemask_ps(_mm256_castsi256_ps(v_cmp));

		while (hit_bits != 0) {
			unsigned long bit_idx = 0;
#ifdef _MSC_VER
			_BitScanForward(&bit_idx, hit_bits);
#else
			bit_idx = (unsigned long)__builtin_ctz(hit_bits);
#endif
			size_t idx = i + (size_t)bit_idx;

			if (db->length_chars[idx] <= query_char_cnt) {
				__m256i v_dict = _mm256_load_si256((const __m256i*)db->freqs[idx].counts);
				__m256i v_diff = _mm256_subs_epu8(v_dict, v_qfreq);

				if (_mm256_testz_si256(v_diff, v_diff)) {
					if (result.count < max_results) {
						result.words[result.count].data = db->utf8_ptrs[idx];
						result.words[result.count].size = (size_t)db->length_bytes[idx];
						result.count++;
					}
				}
			}

			hit_bits &= (hit_bits - 1);
		}
	}

	for (; i < db->word_count; i++) {
		if ((db->masks[i] & ~query_mask) == 0 && db->length_chars[i] <= query_char_cnt) {
			__m256i v_dict = _mm256_load_si256((const __m256i*)db->freqs[i].counts);
			__m256i v_diff = _mm256_subs_epu8(v_dict, v_qfreq);

			if (_mm256_testz_si256(v_diff, v_diff)) {
				if (result.count < max_results) {
					result.words[result.count].data = db->utf8_ptrs[i];
					result.words[result.count].size = (size_t)db->length_bytes[i];
					result.count++;
				}
			}
		}
	}

	return result;
}
