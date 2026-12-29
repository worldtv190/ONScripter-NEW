/**
 * UTF-8 decoding regressions.
 * Consult LICENSE file for licensing terms and copyright holders.
 */

#include "Support/Unicode.hpp"

#include <cassert>
#include <string>
#include <string_view>

int main() {
	std::u16string text;
	decodeUTF8Text(std::string_view("\xd8\xb3!", 3), text);
	assert(text == u"\u0633!");
	text.clear();
	const char truncated[] = {'x', static_cast<char>(0xe2), static_cast<char>(0x82)};
	decodeUTF8Text(std::string_view(truncated, sizeof(truncated)), text);
	assert(text == u"x\ufffd");
	text.clear();
	decodeUTF8Text("\xff\xd8" "A\xf0\x9f\x99\x82", text);
	assert(text == u"\ufffd\ufffdA\U0001f642");

	uint32_t cp = 0;
	assert(decodeUTF8Symbol("\xe2\x82", cp) == 2 && cp == 0xfffd);
	assert(decodeUTF8Symbol("\xff", cp) == 1 && cp == 0xfffd);
	assert(decodeUTF8Symbol("", cp) == 1 && cp == 0);
	text.clear();
	decodeUTF8String("\xe2\x82", text);
	assert(text == u"\ufffd");
	text.clear();
	decodeUTF8String("legacy", text, 6);
	assert(text == u"legac");
}
