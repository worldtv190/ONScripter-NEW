/**
 * Persian paragraph BiDi and OpenType shaping.
 * Consult LICENSE file for licensing terms and copyright holders.
 */

#include "Engine/Components/RtlShaper.hpp"

#include <algorithm>
#include <memory>
#include <numeric>
#include <stdexcept>

namespace {
bool isBreakSpace(uint32_t cp) {
	return cp == ' ' || cp == '\t' || cp == 0x200b;
}

bool isSpecificScript(hb_script_t script) {
	return script != HB_SCRIPT_COMMON && script != HB_SCRIPT_INHERITED && script != HB_SCRIPT_UNKNOWN;
}
}

RtlShaper::RtlShaper(std::span<const Character> text)
    : text(text), types(text.size()), levels(text.size()), scripts(text.size()) {
	if (text.empty())
		return;

	auto *unicode = hb_unicode_funcs_get_default();
	codepoints.reserve(text.size());
	for (const auto &character : text)
		codepoints.push_back(character.codepoint);

	const auto length = static_cast<FriBidiStrIndex>(text.size());
	std::vector<FriBidiBracketType> brackets(text.size());
	fribidi_get_bidi_types(codepoints.data(), length, types.data());
	fribidi_get_bracket_types(codepoints.data(), length, types.data(), brackets.data());
	baseDirection = FRIBIDI_PAR_ON;
	if (!fribidi_get_par_embedding_levels_ex(types.data(), brackets.data(), length, &baseDirection, levels.data()))
		throw std::runtime_error("Unable to resolve Persian paragraph BiDi levels");
	// FriBidi leaves ON unchanged if P2/P3 found no strong character outside isolates.
	if (baseDirection == FRIBIDI_PAR_ON) {
		baseDirection = FRIBIDI_PAR_RTL;
		if (!fribidi_get_par_embedding_levels_ex(types.data(), brackets.data(), length, &baseDirection, levels.data()))
			throw std::runtime_error("Unable to resolve fallback Persian paragraph BiDi levels");
	}

	// Resolve Common and Inherited characters within each directional span.
	for (size_t begin = 0; begin < text.size();) {
		size_t end = begin + 1;
		while (end < text.size() && levels[end] == levels[begin]) ++end;
		hb_script_t script = (levels[begin] & 1) ? HB_SCRIPT_ARABIC : HB_SCRIPT_LATIN;
		for (size_t i = begin; i < end; ++i) {
			const auto candidate = hb_unicode_script(unicode, codepoints[i]);
			if (isSpecificScript(candidate)) {
				script = candidate;
				break;
			}
		}
		for (size_t i = begin; i < end; ++i) {
			const auto candidate = hb_unicode_script(unicode, codepoints[i]);
			if (isSpecificScript(candidate))
				script = candidate;
			scripts[i] = script;
		}
		begin = end;
	}
}

std::vector<RtlShaper::Glyph> RtlShaper::shape(size_t begin, size_t end) const {
	std::vector<Glyph> result;
	std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)> buffer(hb_buffer_create(), hb_buffer_destroy);
	for (size_t start = begin; start < end;) {
		size_t stop = start + 1;
		while (stop < end && levels[stop] == levels[start] && scripts[stop] == scripts[start] && text[stop].font == text[start].font)
			++stop;

		const bool rtl = levels[start] & 1;
		hb_buffer_reset(buffer.get());
		// HarfBuzz applies directional mirroring during shaping. Supply logical codepoints once.
		hb_buffer_set_direction(buffer.get(), rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
		hb_buffer_set_script(buffer.get(), scripts[start]);
		hb_buffer_set_language(buffer.get(), hb_language_from_string("fa", -1));
		hb_buffer_set_cluster_level(buffer.get(), HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
		hb_buffer_set_flags(buffer.get(), HB_BUFFER_FLAG_REMOVE_DEFAULT_IGNORABLES);
		// Context outside a font run can still affect joining. Keep context within the line.
		hb_buffer_add_utf32(buffer.get(), codepoints.data() + begin, static_cast<int>(end - begin),
		                    static_cast<unsigned>(start - begin), static_cast<int>(stop - start));
		hb_shape(text[start].font, buffer.get(), nullptr, 0);

		unsigned count = 0;
		const auto *info = hb_buffer_get_glyph_infos(buffer.get(), &count);
		const auto *positions = hb_buffer_get_glyph_positions(buffer.get(), nullptr);
		for (unsigned i = 0; i < count; ++i) {
			const auto cluster = begin + info[i].cluster;
			const bool lastInCluster = i + 1 == count || info[i].cluster != info[i + 1].cluster;
			const float spacing = lastInCluster && scripts[cluster] != HB_SCRIPT_ARABIC ? text[cluster].spacing : 0;
			result.push_back({info[i].codepoint, cluster,
			                  positions[i].x_advance / 64.0f + spacing,
			                  positions[i].x_offset / 64.0f, positions[i].y_offset / 64.0f, rtl});
		}
		start = stop;
	}
	return result;
}

RtlShaper::Line RtlShaper::makeLine(size_t begin, size_t end) const {
	Line line{begin, end, shape(begin, end), baseDirection == FRIBIDI_PAR_RTL};
	if (begin == end)
		return line;

	auto lineLevels = levels; // Rule L1 mutates the levels of trailing whitespace.
	std::vector<FriBidiStrIndex> map(text.size());
	std::iota(map.begin(), map.end(), 0);
	if (!fribidi_reorder_line(FRIBIDI_FLAGS_DEFAULT & ~FRIBIDI_FLAG_REORDER_NSM, types.data(),
	                          static_cast<FriBidiStrIndex>(end - begin), static_cast<FriBidiStrIndex>(begin),
	                          baseDirection, lineLevels.data(), nullptr, map.data()))
		throw std::runtime_error("Unable to reorder Persian line");

	std::vector<size_t> visualRank(end - begin);
	for (size_t i = begin; i < end; ++i)
		visualRank[map[i] - begin] = i;
	std::stable_sort(line.glyphs.begin(), line.glyphs.end(), [&](const auto &a, const auto &b) {
		return visualRank[a.cluster - begin] < visualRank[b.cluster - begin];
	});
	return line;
}

std::vector<RtlShaper::Line> RtlShaper::wrap(float width, bool fitted) const {
	if (text.empty() || fitted || width <= 0)
		return {makeLine(0, text.size())};

	std::vector<float> advances(text.size());
	std::vector<bool> clusterStarts(text.size() + 1);
	for (const auto &glyph : shape(0, text.size())) {
		advances[glyph.cluster] += glyph.advance;
		clusterStarts[glyph.cluster] = true;
	}
	clusterStarts.back() = true;

	std::vector<Line> lines;
	for (size_t begin = 0; begin < text.size();) {
		size_t end = begin;
		size_t lastSpace = begin;
		float used = 0;
		do {
			do {
				if (isBreakSpace(text[end].codepoint) && !text[end].noBreak)
					lastSpace = end;
				used += advances[end++];
			} while (!clusterStarts[end]);
		} while (end < text.size() && used + advances[end] <= width);

		if (end < text.size() && (!isBreakSpace(text[end].codepoint) || text[end].noBreak) && lastSpace > begin)
			end = lastSpace;
		while (end < text.size() && end > begin && text[end - 1].noBreak && text[end].noBreak)
			++end;
		// A zero-width break may have no glyph of its own.
		while (!clusterStarts[end] && end != lastSpace) ++end;

		auto visibleEnd = end;
		while (visibleEnd > begin && isBreakSpace(text[visibleEnd - 1].codepoint)) --visibleEnd;
		auto line = makeLine(begin, visibleEnd);
		// Reshaping at a new line boundary can increase advances. Recheck and
		// retreat to a prior breakable space when available.
		while (std::accumulate(line.glyphs.begin(), line.glyphs.end(), 0.0f,
		                       [](float sum, const auto &glyph) { return sum + glyph.advance; }) > width) {
			auto previous = visibleEnd;
			while (previous > begin && (!isBreakSpace(text[previous - 1].codepoint) || text[previous - 1].noBreak)) --previous;
			if (previous <= begin + 1)
				break;
			end = previous;
			visibleEnd = previous - 1;
			line = makeLine(begin, visibleEnd);
		}

		lines.push_back(std::move(line));
		begin = end;
		while (begin < text.size() && isBreakSpace(text[begin].codepoint) && !text[begin].noBreak) ++begin;
	}
	return lines;
}
