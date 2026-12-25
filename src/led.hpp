// Karltron bicolor polarity LED, drawn by hand - the one place the LED look
// lives. Rack's LightWidget color overlay did not tint from the engine
// lights in testing (Dec 23 - disks stayed amber), so this reads the
// module's two light halves directly. Off = dark disk; lit = colored lens
// whose alpha and halo scale with brightness. Include after plugin.hpp
// (relies on its using-directives for rack names).
#pragma once
#include <widget/Widget.hpp>

// internal option for the channel LED pair (Karl, Dec 23): the house default
// is green = positive / red = negative; YELLOW_BLUE is the alternate pair
// (yellow = positive / blue = negative) for a future dark edition. Flip the
// one line below to switch.
enum class LedPalette { RED_GREEN, YELLOW_BLUE };
static const LedPalette LED_PALETTE = LedPalette::RED_GREEN;

struct PolarityLed : Widget {
	engine::Module* module = nullptr;
	int posId = 0;
	int negId = 0;

	PolarityLed() {
		// 6mm box so the hardware-size lens (5.4mm disk, per the panel photo)
		// and its lit halo fit
		box.size = mm2px(Vec(6.f, 6.f));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		// the -t 1 screenshot re-render path draws a null-module instance of
		// every widget; it shows the unlit disk only so captures keep the
		// LED positions (the live scene has the real module and gets colors)
		float bpos = 0.f, bneg = 0.f;
		if (module) {
			bpos = module->lights[posId].getBrightness();
			bneg = module->lights[negId].getBrightness();
		}
		float cx = box.size.x / 2.f, cy = box.size.y / 2.f;
		float r = box.size.x / 2.f;
		// unlit: dark disk on the light panel
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, cx, cy, r * 0.9f);
		nvgFillColor(args.vg, nvgRGBA(0x2a, 0x2a, 0x2a, 0xff));
		nvgFill(args.vg);
		float b = std::max(bpos, bneg);
		if (b <= 0.001f) return;
		NVGcolor col = bpos >= bneg
			? (LED_PALETTE == LedPalette::RED_GREEN ? SCHEME_GREEN : SCHEME_YELLOW)
			: (LED_PALETTE == LedPalette::RED_GREEN ? SCHEME_RED : SCHEME_BLUE);
		unsigned char cr = (unsigned char)(col.r * 255.f);
		unsigned char cg = (unsigned char)(col.g * 255.f);
		unsigned char cb = (unsigned char)(col.b * 255.f);
		// halo
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, cx, cy, r * 1.2f);
		nvgFillColor(args.vg, nvgRGBA(cr, cg, cb, (unsigned char)(b * 60.f)));
		nvgFill(args.vg);
		// lens
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, cx, cy, r * 0.9f);
		nvgFillColor(args.vg, nvgRGBA(cr, cg, cb,
			(unsigned char)(60.f + b * 195.f)));
		nvgFill(args.vg);
	}
};
