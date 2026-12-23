// Karl-style knob: black ribbed skirt, static colored wedge, rotating colored pointer.
// Panel art carries title/labels/snail; knobs are widgets so they must rotate live.
// Include after plugin.hpp (relies on its using-directives for rack names).
#pragma once
#include <app/Knob.hpp>
#include <window/Svg.hpp>
#include <math.h>

struct KarlKnob : Knob {
	float col[3] = {0.9f, 0.8f, 0.2f};

	void setCol(float r, float g, float b) {
		col[0] = r; col[1] = g; col[2] = b;
	}

	KarlKnob() {
		box.size = mm2px(Vec(16.f, 16.f));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		Knob::drawLayer(args, layer);
		float R = box.size.x / 2.f;
		Vec c = box.size.div(2.f);
		int cr = (int)(col[0] * 255), cg = (int)(col[1] * 255), cb = (int)(col[2] * 255);

		// ribbed skirt
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, R - 0.6f);
		nvgFillColor(args.vg, nvgRGBA(0x1b, 0x1b, 0x1b, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		for (int i = 0; i < 36; i++) {
			float a = 2.f * M_PI * i / 36.f;
			nvgMoveTo(args.vg, c.x + cosf(a) * (R - 2.6f), c.y + sinf(a) * (R - 2.6f));
			nvgLineTo(args.vg, c.x + cosf(a) * (R - 0.8f), c.y + sinf(a) * (R - 0.8f));
		}
		nvgStrokeColor(args.vg, nvgRGBA(0x55, 0x5d, 0x66, 255)); // slate ribs offset the black body
		nvgStrokeWidth(args.vg, R * 0.12f); // Karl: gray lines need to be bigger to read
		nvgStroke(args.vg);
		// inner face
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, R - 2.8f);
		nvgFillColor(args.vg, nvgRGBA(0x14, 0x14, 0x14, 255));
		nvgFill(args.vg);
		// pointer at value angle (-135..+135 degrees from top), color = function color
		float norm = 0.5f;
		engine::ParamQuantity* pq = getParamQuantity();
		if (pq && pq->getMaxValue() > pq->getMinValue()) {
			norm = (pq->getValue() - pq->getMinValue()) / (pq->getMaxValue() - pq->getMinValue());
		}
		float ang = M_PI * (-135.f + 270.f * norm) / 180.f;
		// colored wedge on the OPPOSITE side of the pointer (counterweight
		// look, as on Karl's panels), rotating with the knob
		// (nanovg angle 0 = +x, y down; pointer dir (sin a, -cos a) = a - 90 deg)
		float th = ang + M_PI / 2.f;
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, c.x, c.y);
		nvgArc(args.vg, c.x, c.y, R * 0.62f, th - 0.7f, th + 0.7f, NVG_CW);
		nvgClosePath(args.vg);
		nvgFillColor(args.vg, nvgRGBA(cr, cg, cb, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, c.x, c.y);
		nvgLineTo(args.vg, c.x + sinf(ang) * (R - 1.6f), c.y - cosf(ang) * (R - 1.6f));
		nvgStrokeColor(args.vg, nvgRGBA(cr, cg, cb, 255));
		nvgStrokeWidth(args.vg, R * 0.13f);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
	}
};

// Karl's metal-top knob (Dual Delay / TM2 panels): same black ribbed skirt,
// polished silver dome, white pointer line on the dome.
struct MetalKnob : Knob {
	MetalKnob() {
		box.size = mm2px(Vec(16.f, 16.f));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		float R = box.size.x / 2.f;
		Vec c = box.size.div(2.f);
		// ribbed skirt (same stock as KarlKnob)
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, R - 0.6f);
		nvgFillColor(args.vg, nvgRGBA(0x1b, 0x1b, 0x1b, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		for (int i = 0; i < 36; i++) {
			float a = 2.f * M_PI * i / 36.f;
			nvgMoveTo(args.vg, c.x + cosf(a) * (R - 2.6f), c.y + sinf(a) * (R - 2.6f));
			nvgLineTo(args.vg, c.x + cosf(a) * (R - 0.8f), c.y + sinf(a) * (R - 0.8f));
		}
		nvgStrokeColor(args.vg, nvgRGBA(0x55, 0x5d, 0x66, 255));
		nvgStrokeWidth(args.vg, R * 0.12f);
		nvgStroke(args.vg);
		// polished dome, highlight up-left like the render; kept smaller than
		// the skirt so the black ribs stay visible (first pass looked like a
		// pearl ball)
		float r2 = R - 4.2f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, r2);
		NVGpaint g = nvgRadialGradient(args.vg, c.x - r2 * 0.35f, c.y - r2 * 0.35f, r2 * 0.15f, r2,
			nvgRGBA(0xdf, 0xe3, 0xe6, 255), nvgRGBA(0x84, 0x89, 0x8f, 255));
		nvgFillPaint(args.vg, g);
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, r2);
		nvgStrokeColor(args.vg, nvgRGBA(0x66, 0x6c, 0x72, 255));
		nvgStrokeWidth(args.vg, 0.8f);
		nvgStroke(args.vg);
		// white pointer line on the dome
		float norm = 0.5f;
		engine::ParamQuantity* pq = getParamQuantity();
		if (pq && pq->getMaxValue() > pq->getMinValue()) {
			norm = (pq->getValue() - pq->getMinValue()) / (pq->getMaxValue() - pq->getMinValue());
		}
		float ang = M_PI * (-135.f + 270.f * norm) / 180.f;
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, c.x + sinf(ang) * r2 * 0.25f, c.y - cosf(ang) * r2 * 0.25f);
		nvgLineTo(args.vg, c.x + sinf(ang) * (r2 - 0.6f), c.y - cosf(ang) * (r2 - 0.6f));
		nvgStrokeColor(args.vg, nvgRGBA(0xf0, 0xf0, 0xf0, 255));
		nvgStrokeWidth(args.vg, R * 0.10f);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
	}
};

// Karl's small mixer-channel knob (mixer panel): metal ring skirt, glossy
// black dome, white dot marker at the value angle.
struct DotKnob : Knob {
	DotKnob() {
		box.size = mm2px(Vec(10.f, 10.f));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		float R = box.size.x / 2.f;
		Vec c = box.size.div(2.f);
		nvgBeginPath(args.vg); // metal ring skirt
		nvgCircle(args.vg, c.x, c.y, R - 0.4f);
		NVGpaint g = nvgLinearGradient(args.vg, c.x - R, c.y - R, c.x + R, c.y + R,
			nvgRGBA(0xd6, 0xda, 0xde, 255), nvgRGBA(0x77, 0x7d, 0x83, 255));
		nvgFillPaint(args.vg, g);
		nvgFill(args.vg);
		float r2 = R - 1.7f;
		nvgBeginPath(args.vg); // glossy black dome
		nvgCircle(args.vg, c.x, c.y, r2);
		NVGpaint d = nvgRadialGradient(args.vg, c.x - r2 * 0.35f, c.y - r2 * 0.35f, r2 * 0.15f, r2,
			nvgRGBA(0x3a, 0x3a, 0x3a, 255), nvgRGBA(0x0a, 0x0a, 0x0a, 255));
		nvgFillPaint(args.vg, d);
		nvgFill(args.vg);
		// white dot at value angle
		float norm = 0.5f;
		engine::ParamQuantity* pq = getParamQuantity();
		if (pq && pq->getMaxValue() > pq->getMinValue()) {
			norm = (pq->getValue() - pq->getMinValue()) / (pq->getMaxValue() - pq->getMinValue());
		}
		float ang = M_PI * (-135.f + 270.f * norm) / 180.f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x + sinf(ang) * (r2 - 1.4f), c.y - cosf(ang) * (r2 - 1.4f), r2 * 0.18f);
		nvgFillColor(args.vg, nvgRGBA(0xf2, 0xf2, 0xf2, 255));
		nvgFill(args.vg);
	}
};