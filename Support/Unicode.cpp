/**
 *  Unicode.cpp
 *  ONScripter-RU
 *
 *  Contains code to convert between UTF-8 and a variant of UTF-16.
 *
 *  Consult LICENSE file for licensing terms and copyright holders.
 */

#include "Support/Unicode.hpp"

namespace {
constexpr uint32_t replacementCharacter = 0xfffd;

int decodeSymbol(const char *input, int limit, uint32_t &codepoint) {
	codepoint = 0;
	uint32_t state = 0;
	for (int i = 0; limit < 0 || i < limit; ++i) {
		const auto byte = static_cast<uint8_t>(input[i]);
		if (byte == 0) {
			codepoint = i == 0 ? 0 : replacementCharacter;
			return i;
		}
		if (decodeUTF8(&state, &codepoint, byte) == 0)
			return i + 1;
		if (state == 1) {
			codepoint = replacementCharacter;
			// Leave a possible new character for the next call.
			return i > 0 && (byte & 0xc0) != 0x80 ? i : i + 1;
		}
	}
	codepoint = replacementCharacter;
	return limit;
}
}

int decodeUTF8Symbol(const char *inBuf, uint32_t &codepoint) {
	const auto length = decodeSymbol(inBuf, -1, codepoint);
	if (length == 0)
		return 1; // Preserve the length of a NUL symbol.
	return length;
}

template <typename T>
inline void decodeUTF8StringInternal(const char *inBuf, T &outBuf, int endpos) {
	for (int pos = 0; (endpos < 0 || pos < endpos) && inBuf[pos];) {
		uint32_t codepoint;
		pos += decodeSymbol(inBuf + pos, endpos < 0 ? -1 : endpos - pos, codepoint);
		// Preserve the legacy decoder's terminal byte boundary and narrowing.
		if (pos == endpos)
			break;
		outBuf += static_cast<typename T::value_type>(codepoint);
	}
}

void decodeUTF8Text(std::string_view input, std::u16string &outBuf) {
	while (!input.empty() && input.front() != '\0') {
		uint32_t codepoint;
		const auto length = decodeSymbol(input.data(), static_cast<int>(input.size()), codepoint);
		input.remove_prefix(length);
		if (codepoint <= 0xffff) {
			outBuf += static_cast<char16_t>(codepoint);
		} else {
			codepoint -= 0x10000;
			outBuf += static_cast<char16_t>(0xd800 + (codepoint >> 10));
			outBuf += static_cast<char16_t>(0xdc00 + (codepoint & 0x3ff));
		}
	}
}

template <>
void decodeUTF8String(const char *inBuf, std::u16string &outBuf, int endpos) {
	decodeUTF8StringInternal(inBuf, outBuf, endpos);
}

template <>
void decodeUTF8String(const char *inBuf, std::wstring &outBuf, int endpos) {
	decodeUTF8StringInternal(inBuf, outBuf, endpos);
}

template <typename T>
static inline std::string decodeUTF16StringGeneric(T &&inBuf) {
	std::string result;
	// Taken from UTF-8 CPP
	for (auto cp : inBuf) {
		if (cp < 0x80) { // one octet
			result += static_cast<char>(cp);
		} else if (cp < 0x800) { // two octets
			result += static_cast<char>((cp >> 6) | 0xc0);
			result += static_cast<char>((cp & 0x3f) | 0x80);
		} else if (cp < 0x10000) { // three octets
			result += static_cast<char>((cp >> 12) | 0xe0);
			result += static_cast<char>(((cp >> 6) & 0x3f) | 0x80);
			result += static_cast<char>((cp & 0x3f) | 0x80);
		} else { // four octets
			result += static_cast<char>((cp >> 18) | 0xf0);
			result += static_cast<char>(((cp >> 12) & 0x3f) | 0x80);
			result += static_cast<char>(((cp >> 6) & 0x3f) | 0x80);
			result += static_cast<char>((cp & 0x3f) | 0x80);
		}
	}
	return result;
}

template <>
std::string decodeUTF16String(std::u16string &&inBuf) {
	return decodeUTF16StringGeneric(inBuf);
}

template <>
std::string decodeUTF16String(std::wstring &&inBuf) {
	return decodeUTF16StringGeneric(inBuf);
}

template <>
std::string decodeUTF16String(std::u16string &inBuf) {
	return decodeUTF16StringGeneric(inBuf);
}

template <>
std::string decodeUTF16String(std::wstring &inBuf) {
	return decodeUTF16StringGeneric(inBuf);
}

template <>
std::string decodeUTF16String(char16_t *inBuf) {
	return decodeUTF16StringGeneric(std::u16string(inBuf));
}

template <>
std::string decodeUTF16String(wchar_t *inBuf) {
	return decodeUTF16StringGeneric(std::wstring(inBuf));
}

const uint8_t utf8d[]{
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // 00..1f
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // 20..3f
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // 40..5f
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, // 60..7f
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, // 80..9f
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, // a0..bf
	8, 8, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, // c0..df
	0xa, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x3, 0x4, 0x3, 0x3,                 // e0..ef
	0xb, 0x6, 0x6, 0x6, 0x5, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0x8,                 // f0..ff
	0x0, 0x1, 0x2, 0x3, 0x5, 0x8, 0x7, 0x1, 0x1, 0x1, 0x4, 0x6, 0x1, 0x1, 0x1, 0x1,                 // s0..s0
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 0, 1, 1, 1, 1, 1, 1, // s1..s2
	1, 2, 1, 1, 1, 1, 1, 2, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, // s3..s4
	1, 2, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 1, 3, 1, 1, 1, 1, 1, 1, // s5..s6
	1, 3, 1, 1, 1, 1, 1, 3, 1, 3, 1, 1, 1, 1, 1, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, // s7..s8
};
