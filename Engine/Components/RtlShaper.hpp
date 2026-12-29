/**
 * Persian paragraph BiDi and OpenType shaping.
 * Consult LICENSE file for licensing terms and copyright holders.
 */

#pragma once

#include <fribidi.h>
#include <hb.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

class RtlShaper {
public:
	struct Character {
		uint32_t codepoint;
		hb_font_t *font;
		float spacing{0};
		bool noBreak{false};
	};

	struct Glyph {
		uint32_t index;
		size_t cluster; // Logical source index, also the dominant style index.
		float advance;
		float xOffset;
		float yOffset;
		bool rtl;
	};

	struct Line {
		size_t begin, end;
		std::vector<Glyph> glyphs; // Left-to-right visual order.
		bool rtl; // Resolved paragraph direction, shared by all wrapped lines.
	};

	explicit RtlShaper(std::span<const Character> text);
	std::vector<Line> wrap(float width, bool fitted = false) const;

private:
	std::vector<Glyph> shape(size_t begin, size_t end) const;
	Line makeLine(size_t begin, size_t end) const;

	std::span<const Character> text;
	std::vector<FriBidiChar> codepoints;
	std::vector<FriBidiCharType> types;
	std::vector<FriBidiLevel> levels;
	std::vector<hb_script_t> scripts;
	FriBidiParType baseDirection{FRIBIDI_PAR_RTL};
};
