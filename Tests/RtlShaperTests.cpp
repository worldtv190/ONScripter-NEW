/**
 * Persian shaping regressions using the Vazirmatn Regular fixture.
 * Consult LICENSE file for licensing terms and copyright holders.
 */

#include "Engine/Components/RtlShaper.hpp"

#include <hb-ot.h>

#include <algorithm>
#include <cassert>
#include <string>
#include <string_view>

namespace {
std::vector<RtlShaper::Line> shape(hb_font_t *font, std::u32string_view text, float width = 0, bool noBreak = false, float spacing = 0) {
	std::vector<RtlShaper::Character> input;
	for (auto cp : text) input.push_back({cp, font, spacing, noBreak});
	return RtlShaper(input).wrap(width);
}

float lineWidth(const RtlShaper::Line &line) {
	float width = 0;
	for (const auto &glyph : line.glyphs) width += glyph.advance;
	return width;
}

std::u32string visualCharacters(const RtlShaper::Line &line, std::u32string_view logical) {
	std::u32string result;
	for (const auto &glyph : line.glyphs) result += logical[glyph.cluster];
	return result;
}

void testBidi(hb_font_t *font) {
	const std::u32string_view persian = U"\u067e\u06af.";
	const auto persianLine = shape(font, persian).front();
	assert(persianLine.rtl);
	assert(visualCharacters(persianLine, persian) == U".\u06af\u067e");
	const std::u32string_view english = U"Hello.";
	const auto englishLine = shape(font, english).front();
	assert(!englishLine.rtl);
	assert(visualCharacters(englishLine, english) == english);
	const std::u32string_view englishLeading = U"ABC \u067e\u06af.";
	const auto englishLeadingLine = shape(font, englishLeading).front();
	assert(!englishLeadingLine.rtl);
	assert(visualCharacters(englishLeadingLine, englishLeading) == U"ABC \u06af\u067e.");
	const std::u32string_view neutral = U"123!?";
	assert(visualCharacters(shape(font, neutral).front(), neutral) == U"?!123");
	const std::u32string_view digitsAndEllipsis = U"123...";
	assert(visualCharacters(shape(font, digitsAndEllipsis).front(), digitsAndEllipsis) == U"...123");
	for (const std::u32string_view weak : {U"123", U"...", U"123..."})
		assert(shape(font, weak).front().rtl);
	assert(visualCharacters(shape(font, U"123").front(), U"123") == U"123");

	const std::u32string_view mixed = U"\u067e ABC 1.11 \u06af";
	const auto mixedLine = shape(font, mixed).front();
	assert(mixedLine.rtl);
	assert(visualCharacters(mixedLine, mixed) == U"\u06af ABC 1.11 \u067e");
	const std::u32string_view numbers = U"\u067e \u06f1\u06f2\u06f3 \u06af";
	assert(visualCharacters(shape(font, numbers).front(), numbers) == U"\u06af \u06f1\u06f2\u06f3 \u067e");

	const auto brackets = shape(font, U"(\u067e)").front().glyphs;
	assert(brackets.size() == 3);
	assert(brackets.front().cluster == 2 && brackets.back().cluster == 0);
	hb_codepoint_t open = 0, close = 0;
	assert(hb_font_get_nominal_glyph(font, '(', &open));
	assert(hb_font_get_nominal_glyph(font, ')', &close));
	assert(brackets.front().index == open && brackets.back().index == close);

	const auto paired = shape(font, U"\u067e (ABC) \u06af").front().glyphs;
	assert(paired[2].index == open && paired[6].index == close);
}

void testClusters(hb_font_t *font) {
	const auto joined = shape(font, U"\u0628\u0628").front().glyphs;
	const auto separated = shape(font, U"\u0628\u200c\u0628").front().glyphs;
	const auto isolated = shape(font, U"\u0628").front().glyphs.front().index;
	assert(joined.size() == 2 && separated.size() == 2);
	assert(joined[0].index != isolated && joined[1].index != isolated);
	assert(separated[0].index == isolated && separated[1].index == isolated);
	assert(separated[0].cluster > separated[1].cluster);

	const auto marks = shape(font, U"\u0645\u064f").front().glyphs;
	assert(marks.size() >= 2);
	assert(std::ranges::all_of(marks, [](const auto &glyph) { return glyph.cluster == 0; }));
	assert(std::ranges::any_of(marks, [](const auto &glyph) { return glyph.advance == 0 && (glyph.xOffset != 0 || glyph.yOffset != 0); }));

	const auto ligature = shape(font, U"\u0644\u0627").front().glyphs;
	assert(ligature.size() == 1);
	assert(ligature.front().cluster == 0);
}

void testWrapping(hb_font_t *font) {
	const auto word = shape(font, U"\u0633\u0644\u0627\u0645").front();
	float width = 1;
	for (const auto &glyph : word.glyphs) width += glyph.advance;
	const auto wrapped = shape(font, U"\u0633\u0644\u0627\u0645 \u0633\u0644\u0627\u0645", width);
	assert(wrapped.size() == 2);
	assert(wrapped[0].begin == 0 && wrapped[0].end == 4);
	assert(wrapped[1].begin == 5 && wrapped[1].end == 9);
	assert(wrapped[0].rtl && wrapped[1].rtl);
	for (size_t i = 0; i < word.glyphs.size(); ++i) {
		assert(wrapped[0].glyphs[i].index == word.glyphs[i].index);
		assert(wrapped[1].glyphs[i].index == word.glyphs[i].index);
	}
	assert(shape(font, U"\u0633\u0644\u0627\u0645 \u0633\u0644\u0627\u0645", width, true).size() == 1);

	const auto ltrWidth = lineWidth(shape(font, U"Hello.").front());
	const auto mixedWrapped = shape(font, U"Hello. \u0633\u0644\u0627\u0645", ltrWidth);
	assert(mixedWrapped.size() == 2);
	assert(!mixedWrapped[0].rtl && !mixedWrapped[1].rtl);

	const auto oneWordWidth = lineWidth(shape(font, U"WW").front());
	const auto zeroWidthBreak = shape(font, U"i\u200bWW", oneWordWidth);
	assert(zeroWidthBreak.size() == 2);
	assert(zeroWidthBreak[0].begin == 0 && zeroWidthBreak[0].end == 1);
	assert(zeroWidthBreak[1].begin == 2 && zeroWidthBreak[1].end == 4);
}

void testSpacing(hb_font_t *font) {
	const std::u32string_view text = U"\u0628\u0628AB";
	const auto plain = shape(font, text).front().glyphs;
	const auto spaced = shape(font, text, 0, false, 3).front().glyphs;
	assert(plain.size() == 4 && spaced.size() == plain.size());
	for (size_t i = 0; i < plain.size(); ++i) {
		assert(plain[i].index == spaced[i].index && plain[i].cluster == spaced[i].cluster);
		assert(spaced[i].advance == plain[i].advance + (plain[i].cluster >= 2 ? 3 : 0));
	}
}


}

int main(int argc, char **argv) {
	assert(argc == 2);
	auto *blob = hb_blob_create_from_file_or_fail(argv[1]);
	assert(blob && hb_blob_get_length(blob));
	auto *face = hb_face_create(blob, 0);
	hb_blob_destroy(blob);
	auto *font = hb_font_create(face);
	hb_face_destroy(face);
	hb_ot_font_set_funcs(font);
	hb_font_set_scale(font, 32 * 64, 32 * 64);

	testBidi(font);
	testClusters(font);
	testWrapping(font);
	testSpacing(font);
	hb_font_destroy(font);
}
