// Karltron snail brand mark, drawn as a nanovg texture.
// Rack's SVG renderer ignores <image> elements, so panel SVGs carry no
// raster; this widget paints res/snail.png at its panel position instead.
// Include after plugin.hpp (relies on its using-directives for rack names).
#pragma once
#include <widget/Widget.hpp>

struct SnailWidget : Widget {
	// black ink is the house snail for light panels; dark panels (Shady) get
	// the white-ink twin, per the hardware renders
	bool white = false;

	SnailWidget() {
		box.size = mm2px(Vec(13.f, 7.15f));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		// Window caches by path; re-fetch per frame per its API contract
		std::shared_ptr<Image> img = APP->window->loadImage(
			asset::plugin(pluginInstance, white ? "res/snail_white.png" : "res/snail.png"));
		if (!img) return;
		nvgSave(args.vg);
		// nvgImagePattern RETURNS the paint; it must be passed to nvgFillPaint
		// before filling (mschack's Widget_Image does the same). Filling without
		// it reuses the previous paint -> white box.
		NVGpaint paint = nvgImagePattern(args.vg, 0, 0, box.size.x, box.size.y, 0, img->handle, 1.f);
		nvgBeginPath(args.vg);
		nvgRect(args.vg, 0, 0, box.size.x, box.size.y);
		nvgFillPaint(args.vg, paint);
		nvgFill(args.vg);
		nvgRestore(args.vg);
	}
};