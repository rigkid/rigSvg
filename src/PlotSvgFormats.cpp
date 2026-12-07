#include "PlotSvgFormats.h"

#include "CPaintLibrary.h"
#include "ParsedPathDoc.h"
#include "PathEllipticArc.h"
#include "PlotFormatRegistry.h"
#include "SvgLoader.h"
#include "SvgWriter.h"
#include "ecs/MEcs.h"

#include <spdlog/spdlog.h>
#include <vector>

namespace rigkit {
namespace svg {
namespace {

void flipParsedSvgY(plot::ParsedPathDoc& doc) {
	const float H = doc.contentH;
	if (H <= 1e-4f) {
		return;
	}
	auto flipPt = [H](glm::vec2& p) { p.y = H - p.y; };
	for (auto& layer : doc.layers) {
		for (auto& path : layer.paths.paths) {
			for (auto& cmd : path.commands) {
				if (cmd.type == ecs::CPath::Cmd::Close) {
					continue;
				}
				if (cmd.type == ecs::CPath::Cmd::ArcTo) {
					path::applyLinear(cmd, 1.f, 0.f, 0.f, -1.f);
				}
				flipPt(cmd.p);
				if (cmd.type == ecs::CPath::Cmd::CubicTo || cmd.type == ecs::CPath::Cmd::QuadTo) {
					flipPt(cmd.c1);
				}
				if (cmd.type == ecs::CPath::Cmd::CubicTo) {
					flipPt(cmd.c2);
				}
			}
		}
		for (auto& img : layer.images) {
			img.pos.y = H - img.pos.y - img.size.y;
		}
	}
}

void flattenToPenStrokes(plot::ParsedPathDoc& parsed) {
	for (auto& layer : parsed.layers) {
		auto& bag = layer.paths;
		const size_t n = bag.paths.size();
		if (n == 0) {
			continue;
		}
		std::vector<uint8_t> wasFilled(n, 0);
		std::vector<uint8_t> wasStroked(n, 0);
		std::vector<glm::vec4> fillC(n, layer.layerColor);
		std::vector<glm::vec4> strokeC(n, layer.layerColor);
		std::vector<float> widths(n, 1.f);
		std::vector<int32_t> fillPaint(n, ecs::kPaintSolid);
		std::vector<int32_t> strokePaint(n, ecs::kPaintSolid);
		for (size_t i = 0; i < n; ++i) {
			wasFilled[i] = bag.isFilled(i) ? 1 : 0;
			wasStroked[i] = bag.isStroked(i) ? 1 : 0;
			if (i < bag.pathColors.size()) {
				fillC[i] = bag.pathColors[i];
			}
			if (i < bag.pathStrokeColors.size()) {
				strokeC[i] = bag.pathStrokeColors[i];
			}
			widths[i] = bag.strokeWidth(i, 1.f);
			fillPaint[i] = bag.fillPaint(i);
			strokePaint[i] = bag.strokePaint(i);
		}
		bag.pathFilled.assign(n, 0);
		bag.pathStroked.assign(n, 1);
		bag.pathColors = fillC;
		bag.pathStrokeColors.resize(n);
		bag.pathStrokeWidths.resize(n);
		bag.pathFillPaint.assign(n, ecs::kPaintSolid);
		bag.pathStrokePaint.resize(n);
		for (size_t i = 0; i < n; ++i) {
			if (wasStroked[i]) {
				bag.pathStrokeColors[i] = strokeC[i];
				bag.pathStrokePaint[i] = strokePaint[i];
			} else if (wasFilled[i]) {
				bag.pathStrokeColors[i] = fillC[i];
				bag.pathStrokePaint[i] = fillPaint[i];
			} else {
				bag.pathStrokeColors[i] = fillC[i];
				bag.pathStrokePaint[i] = ecs::kPaintSolid;
			}
			bag.pathStrokeWidths[i] = widths[i] > 0.f ? widths[i] : 1.f;
		}
	}
}

} // namespace

void registerPlotFormats(MEcs& ecs) {
	plot::PlotFormatCodec codec;
	codec.label = "SVG";
	codec.extensions = {".svg"};
	codec.importFn = [](const std::string& path, const plot::FormatImportContext& ctx,
						plot::ParsedPathDoc& out) -> plot::FormatImportResult {
		if (!svg::loadFile(path, out)) {
			spdlog::error("[rigSvg] SVG import failed '{}'", path);
			return {};
		}
		plot::applyPathImportMode(out, ctx.options.svgLayers());
		if (ctx.spatialFrame.screenYUp()) {
			flipParsedSvgY(out);
		}
		plot::FormatImportResult result;
		result.ok = true;
		result.clearExisting = ctx.options.clearExisting(ctx.options.svgPlaceMode);
		return result;
	};
	codec.exportFn = [](const std::string& path, const plot::ParsedPathDoc& doc,
						const plot::FormatExportContext& ctx) -> bool {
		plot::ParsedPathDoc parsed = doc;
		if (!ctx.exportOptions.authoredPaint) {
			flattenToPenStrokes(parsed);
		}
		if (ctx.spatialFrame.screenYUp()) {
			flipParsedSvgY(parsed);
		}
		const float w = ctx.pageSize.x > 0.f ? ctx.pageSize.x : 210.f;
		const float h = ctx.pageSize.y > 0.f ? ctx.pageSize.y : 297.f;
		if (!svg::writeFile(parsed, path, w, h)) {
			spdlog::error("[rigSvg] SVG export failed '{}'", path);
			return false;
		}
		spdlog::info("[rigSvg] exported SVG '{}'", path);
		return true;
	};
	plot::formatRegistry(ecs).registerFormat(std::move(codec));
}

} // namespace svg
} // namespace rigkit
