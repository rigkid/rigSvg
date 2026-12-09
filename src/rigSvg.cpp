#include "rigSvg.h"
#include "PlotSvgFormats.h"

#include "SvgThumbnail.h"
#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"

#include <spdlog/spdlog.h>

#if defined(RIGKIT_HAS_RIGIMGUI)
#include "rigImGui.h"
#endif

namespace rigkit {

rigSvg::rigSvg() : IPack("rigSvg") {}

bool rigSvg::init() {
	spdlog::info("[rigSvg] init");
	return true;
}

void rigSvg::setup() {
	auto* engine = getEngine();
	if (engine) {
		if (auto* ecs = engine->getECSManager()) {
			svg::registerPlotFormats(*ecs);
		}
	}

	spdlog::info("[rigSvg] setup (load/write API ready)");
	registerFileThumbnails();
}

void rigSvg::onUiAttached() {
	registerFileThumbnails();
}

void rigSvg::registerFileThumbnails() {
#if defined(RIGKIT_HAS_RIGIMGUI)
	auto* engine = getEngine();
	if (!engine) {
		return;
	}
	Mui* mui = rigImGui::mui(engine);
	if (!mui) {
		return;
	}
	mui->registerFileThumbnailDecoder(".svg", [](const std::string& path, int maxEdge,
												 Mui::FileThumbnailPixels& out) {
		return svg::rasterizeFileThumbnail(path, maxEdge, out.w, out.h, out.rgba);
	});
#endif
}

} // namespace rigkit

namespace {
struct rigSvgRegistrar {
	rigSvgRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigSvg", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigSvg>());
		});
	}
};
static rigSvgRegistrar rigSvg_auto_reg;
} // namespace
