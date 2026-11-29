#pragma once
#include <stddef.h>
#include <stdint.h>
#include "arena.h"
#include "string8.h"

typedef struct LetterFreqVector {
	_Alignas(32) uint8_t counts[32];
} LetterFreqVector;

typedef struct WordDatabase {
	uint32_t* masks;        	uint8_t* length_chars; 	LetterFreqVector* freqs;        	const char** utf8_ptrs;    	uint16_t* length_bytes; 	size_t            word_count;
} WordDatabase;

typedef struct AnagramResult {
	string8* words;
	size_t count;
} AnagramResult;

void Anagram_BuildQuery(
	const string8* input,
	unsigned int* out_mask,
	LetterFreqVector* out_freq,
	unsigned char* out_char_cnt
);

AnagramResult Anagram_Search(
	const WordDatabase* db,
	unsigned int query_mask,
	const LetterFreqVector* query_freq,
	unsigned char query_char_cnt,
	Arena* temp_arena
);

static inline unsigned char FastRuIndex(const unsigned char* s, size_t* step) {
	if (s[0] == 0xD0) {
		unsigned char b = s[1];
		*step = 2;
		if (b >= 0xB0 && b <= 0xBF) return (unsigned char)(b - 0xB0);      		if (b >= 0x90 && b <= 0xAF) return (unsigned char)(b - 0x90);      		if (b == 0x81) return 5;                                           		return 255;
	}
	if (s[0] == 0xD1) {
		unsigned char b = s[1];
		*step = 2;
		if (b >= 0x80 && b <= 0x8F) return (unsigned char)(b - 0x80 + 16); 		if (b == 0x91) return 5;                                           		return 255;
	}
	*step = 1;
	return 255;
}