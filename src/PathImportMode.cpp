#include "ParsedPathDoc.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace rigkit {
namespace plot {
namespace {

void appendPathSlot(ecs::CPaths& dst, const ecs::CPaths& src, size_t i) {
	if (i >= src.paths.size()) {
		return;
	}
	dst.paths.push_back(src.paths[i]);
	const size_t di = dst.paths.size() - 1;

	auto growByte = [&](std::vector<uint8_t>& d, const std::vector<uint8_t>& s, uint8_t fallback) {
		while (d.size() < di) {
			d.push_back(fallback);
		}
		d.push_back(i < s.size() ? s[i] : fallback);
	};
	auto growFloat = [&](std::vector<float>& d, const std::vector<float>& s, float fallback) {
		while (d.size() < di) {
			d.push_back(fallback);
		}
		d.push_back(i < s.size() ? s[i] : fallback);
	};
	auto growVec4 = [&](std::vector<glm::vec4>& d, const std::vector<glm::vec4>& s,
						const glm::vec4& fallback) {
		while (d.size() < di) {
			d.push_back(fallback);
		}
		d.push_back(i < s.size() ? s[i] : fallback);
	};
	auto growI32 = [&](std::vector<int32_t>& d, const std::vector<int32_t>& s, int32_t fallback) {
		while (d.size() < di) {
			d.push_back(fallback);
		}
		d.push_back(i < s.size() ? s[i] : fallback);
	};

	growVec4(dst.pathColors, src.pathColors, glm::vec4{0.f, 0.f, 0.f, 1.f});
	growByte(dst.pathFilled, src.pathFilled, 0);
	growByte(dst.pathStroked, src.pathStroked, 0);
	growVec4(dst.pathStrokeColors, src.pathStrokeColors, glm::vec4{0.f, 0.f, 0.f, 1.f});
	growFloat(dst.pathStrokeWidths, src.pathStrokeWidths, 1.f);
	growI32(dst.pathFillPaint, src.pathFillPaint, ecs::kPaintSolid);
	growI32(dst.pathStrokePaint, src.pathStrokePaint, ecs::kPaintSolid);
	growByte(dst.pathTravel, src.pathTravel, 0);
	growByte(dst.pathLiteral, src.pathLiteral, 0);
	growByte(dst.pathFillRule, src.pathFillRule, 0);
	growFloat(dst.pathDashOffset, src.pathDashOffset, 0.f);
	growByte(dst.pathStrokeCap, src.pathStrokeCap, 0);
	growByte(dst.pathStrokeJoin, src.pathStrokeJoin, 0);
	growFloat(dst.pathMiterLimit, src.pathMiterLimit, 4.f);
	growFloat(dst.pathFilletOutMm, src.pathFilletOutMm, -1.f);
	growFloat(dst.pathFilletInMm, src.pathFilletInMm, -1.f);

	while (dst.pathZOffsets.size() < di) {
		dst.pathZOffsets.emplace_back();
	}
	dst.pathZOffsets.push_back(i < src.pathZOffsets.size() ? src.pathZOffsets[i]
														   : std::vector<float>{});
	while (dst.path3d.size() < di) {
		dst.path3d.emplace_back();
	}
	dst.path3d.push_back(i < src.path3d.size() ? src.path3d[i] : ecs::CPath3d{});
	while (dst.pathDash.size() < di) {
		dst.pathDash.emplace_back();
	}
	dst.pathDash.push_back(i < src.pathDash.size() ? src.pathDash[i] : std::vector<float>{});
	while (dst.pathClipId.size() < di) {
		dst.pathClipId.emplace_back();
	}
	dst.pathClipId.push_back(i < src.pathClipId.size() ? src.pathClipId[i] : std::string{});
	while (dst.pathId.size() < di) {
		dst.pathId.emplace_back();
	}
	dst.pathId.push_back(i < src.pathId.size() ? src.pathId[i] : std::string{});
}

glm::vec4 pathSortColor(const ecs::CPaths& bag, size_t i, const glm::vec4& layerColor) {
	if (bag.isStroked(i)) {
		if (i < bag.pathStrokeColors.size()) {
			return bag.pathStrokeColors[i];
		}
		return layerColor;
	}
	if (bag.isFilled(i) && i < bag.pathColors.size()) {
		return bag.pathColors[i];
	}
	if (i < bag.pathColors.size()) {
		return bag.pathColors[i];
	}
	return layerColor;
}

uint32_t colorKey(const glm::vec4& c) {
	const auto chan = [](float v) -> uint32_t {
		return static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(v * 255.f)), 0, 255));
	};
	return (chan(c.r) << 24) | (chan(c.g) << 16) | (chan(c.b) << 8) | chan(c.a);
}

std::string colorLayerName(const glm::vec4& c) {
	char buf[32];
	const int r = std::clamp(static_cast<int>(std::lround(c.r * 255.f)), 0, 255);
	const int g = std::clamp(static_cast<int>(std::lround(c.g * 255.f)), 0, 255);
	const int b = std::clamp(static_cast<int>(std::lround(c.b * 255.f)), 0, 255);
	std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", r, g, b);
	return buf;
}

void mergeToSingleLayer(ParsedPathDoc& doc) {
	if (doc.layers.size() <= 1) {
		if (!doc.layers.empty() && doc.layers.front().name.empty()) {
			doc.layers.front().name = "SVG";
		}
		return;
	}
	PathSourceLayer merged;
	merged.name = "SVG";
	merged.layerColor = doc.layers.front().layerColor;
	for (const auto& src : doc.layers) {
		for (size_t i = 0; i < src.paths.paths.size(); ++i) {
			appendPathSlot(merged.paths, src.paths, i);
		}
		merged.images.insert(merged.images.end(), src.images.begin(), src.images.end());
		merged.texts.items.insert(merged.texts.items.end(), src.texts.items.begin(),
								  src.texts.items.end());
	}
	doc.layers.clear();
	doc.layers.push_back(std::move(merged));
}

void splitByColors(ParsedPathDoc& doc) {
	struct Bucket {
		glm::vec4 color{0.f, 0.f, 0.f, 1.f};
		ecs::CPaths paths;
	};
	std::map<uint32_t, Bucket> buckets;
	std::vector<uint32_t> order;

	for (const auto& src : doc.layers) {
		for (size_t i = 0; i < src.paths.paths.size(); ++i) {
			const glm::vec4 c = pathSortColor(src.paths, i, src.layerColor);
			const uint32_t key = colorKey(c);
			auto it = buckets.find(key);
			if (it == buckets.end()) {
				Bucket b;
				b.color = c;
				it = buckets.emplace(key, std::move(b)).first;
				order.push_back(key);
			}
			appendPathSlot(it->second.paths, src.paths, i);
		}
	}

	// Images and text have no stroke/fill colour - keep them on the first layer.
	std::vector<ecs::ImageItem> images;
	ecs::CTexts texts;
	for (auto& src : doc.layers) {
		images.insert(images.end(), src.images.begin(), src.images.end());
		texts.items.insert(texts.items.end(), src.texts.items.begin(), src.texts.items.end());
	}

	doc.layers.clear();
	doc.layers.reserve(order.size());
	for (uint32_t key : order) {
		auto& b = buckets[key];
		PathSourceLayer layer;
		layer.name = colorLayerName(b.color);
		layer.layerColor = b.color;
		layer.paths = std::move(b.paths);
		doc.layers.push_back(std::move(layer));
	}
	if (!images.empty() || !texts.items.empty()) {
		if (doc.layers.empty()) {
			doc.layers.push_back({});
			doc.layers.back().name = images.empty() ? "Text" : "Images";
		}
		doc.layers.front().images = std::move(images);
		doc.layers.front().texts = std::move(texts);
	}
}

} // namespace

void applyPathImportMode(ParsedPathDoc& doc, PathImportMode mode) {
	if (doc.layers.empty()) {
		return;
	}
	switch (mode) {
	case PathImportMode::SingleLayer:
		mergeToSingleLayer(doc);
		break;
	case PathImportMode::ColorsToLayers:
		splitByColors(doc);
		break;
	case PathImportMode::AllLayers:
	default:
		break;
	}
}

} // namespace plot
} // namespace rigkit
