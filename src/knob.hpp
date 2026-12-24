// Karl-style knob library: the one place the knob look lives.
// Shared stock (ribbed skirt, value angle) + three knobs: KarlKnob (black
// ribbed skirt, static colored wedge, rotating colored pointer), MetalKnob
// (Boss-style scalloped skirt, brushed cap), DotKnob (mixer-style black dome,
// white dot). Panel art carries titles/labels/snail; knobs are widgets so
// they rotate live. Include after plugin.hpp (relies on its using-directives).
#pragma once
#include <app/Knob.hpp>
#include <window/Svg.hpp>
#include <GLFW/glfw3.h>
#include <math.h>

// --- palette: edit the look once, here -----------------------------------
struct KnobColor {
	float r, g, b;
};
static const KnobColor KCOL_GREEN  = {0.30f, 0.78f, 0.35f}; // mixer master, uVCO coarse, AD/AR attack, tune/cutoff knobs
static const KnobColor KCOL_YELLOW = {0.95f, 0.80f, 0.20f}; // uVCO fine
static const KnobColor KCOL_WHITE  = {0.95f, 0.95f, 0.92f}; // uVCO fm
static const KnobColor KCOL_BLUE   = {0.25f, 0.55f, 0.95f}; // uVCO pw, Perk depth
static const KnobColor KCOL_RED    = {0.86f, 0.16f, 0.16f}; // AD/AR decay
static const KnobColor KCOL_ORANGE = {0.95f, 0.45f, 0.10f}; // Perk decay, spVCF drive
static const KnobColor KCOL_PINK   = {0.95f, 0.30f, 0.50f}; // Perk resonance, spVCF res

// --- shared stock ---------------------------------------------------------
// param value 0..1; 0.5 when there is no quantity yet (widget setup)
inline float knobNorm(engine::ParamQuantity* pq) {
	if (pq && pq->getMaxValue() > pq->getMinValue()) {
		return (pq->getValue() - pq->getMinValue()) / (pq->getMaxValue() - pq->getMinValue());
	}
	return 0.5f;
}
// pointer angle for a normalized value: -135..+135 deg from top, radians
inline float knobAngle(float norm) {
	return M_PI * (-135.f + 270.f * norm) / 180.f;
}
// black ribbed skirt, shared by KarlKnob and MetalKnob
inline void drawRibbedSkirt(const Widget::DrawArgs& args, Vec c, float R) {
	nvgBeginPath(args.vg);
	nvgCircle(args.vg, c.x, c.y, R - 0.6f);
	nvgFillColor(args.vg, nvgRGBA(0x1b, 0x1b, 0x1b, 255));
	nvgFill(args.vg);
	nvgBeginPath(args.vg);
	for (int i = 0; i < 36; i++) {
		float a = 2.f * M_PI * i / 36.f;
		// ribs reach deeper inward (Karl: more knobbyness)
		nvgMoveTo(args.vg, c.x + cosf(a) * (R - 4.1f), c.y + sinf(a) * (R - 4.1f));
		nvgLineTo(args.vg, c.x + cosf(a) * (R - 0.8f), c.y + sinf(a) * (R - 0.8f));
	}
	nvgStrokeColor(args.vg, nvgRGBA(0x55, 0x5d, 0x66, 255)); // slate ribs offset the black body
	nvgStrokeWidth(args.vg, R * 0.12f); // Karl: gray lines need to be bigger to read
	nvgStroke(args.vg);
}

// --- the knobs -----------------------------------------------------------
struct KarlKnob : Knob {
	float col[3] = {KCOL_YELLOW.r, KCOL_YELLOW.g, KCOL_YELLOW.b};

	void setCol(const KnobColor& c) {
		col[0] = c.r; col[1] = c.g; col[2] = c.b;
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

		drawRibbedSkirt(args, c, R);
		// inner face (smaller than before so the deeper ribs stay visible)
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, R - 4.3f);
		nvgFillColor(args.vg, nvgRGBA(0x14, 0x14, 0x14, 255));
		nvgFill(args.vg);
		// colored wedge on the OPPOSITE side of the pointer (counterweight
		// look, as on Karl's panels), rotating with the knob
		// (nanovg angle 0 = +x, y down; pointer dir (sin a, -cos a) = a - 90 deg)
		float ang = knobAngle(knobNorm(getParamQuantity()));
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

// Trimpot readout: the hover tooltip / drag value line shows the cal scale
// with its multiplier sign ("x1.05"), parsed back from the context menu.
struct TrimQuantity : engine::ParamQuantity {
	std::string getDisplayValueString() override {
		char buf[16];
		snprintf(buf, sizeof(buf), "x%.2f", (double)getValue());
		return buf;
	}

	void setDisplayValueString(std::string s) override {
		size_t i = s.find_first_of("-0123456789");
		if (i != std::string::npos) s = s.substr(i);
		engine::ParamQuantity::setDisplayValueString(s);
	}
};

// Karl's cal trimpots (Saws2 gold dots): tiny brass screw head, slot turns
// with the value. Savvy-user cal: scales one saw's V/oct by 0.9-1.1x (param
// range), defaults 0.95/1.00/1.05 keep the trio phat. The 3 mm target is
// easiest on the wheel (one notch = 0.01 trim); drag works too (both axes,
// incremental); double-click resets to the factory trim; hovering draws a
// value arc from min to current so the mapping is visible.
struct GoldTrimpot : ParamWidget {
	bool dragging = false;
	bool hovered = false;

	GoldTrimpot() {
		box.size = mm2px(Vec(3.2f, 3.2f));
	}

	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
		if (e.action == GLFW_PRESS) {
			dragging = true;
			e.consume(this); // become the drag target so onDragMove fires
		} else if (e.action == GLFW_RELEASE) {
			dragging = false;
		}
	}

	void onDragMove(const DragMoveEvent& e) override {
		if (!dragging) return;
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		// incremental (mouseDelta is per-frame); up/right = trim up,
		// full 0.9-1.1 range in ~50 px of travel
		float v = pq->getValue() + (e.mouseDelta.x - e.mouseDelta.y) * 0.004f;
		pq->setValue(std::max(pq->getMinValue(), std::min(pq->getMaxValue(), v)));
	}

	void onDragEnd(const DragEndEvent& e) override {
		dragging = false;
	}

	void onHoverScroll(const HoverScrollEvent& e) override {
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		float v = pq->getValue() + (float)e.scrollDelta.y * 0.01f;
		pq->setValue(std::max(pq->getMinValue(), std::min(pq->getMaxValue(), v)));
		e.consume(this);
	}

	void onEnter(const EnterEvent& e) override {
		hovered = true;
		ParamWidget::onEnter(e); // tooltip lifecycle lives in the base
	}

	void onLeave(const LeaveEvent& e) override {
		hovered = false;
		ParamWidget::onLeave(e); // tooltip lifecycle lives in the base
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		float R = box.size.x / 2.f;
		Vec c = box.size.div(2.f);
		float S = box.size.y / 3.2f; // px per mm
		ParamQuantity* pq = getParamQuantity();
		nvgBeginPath(args.vg); // brass head
		nvgCircle(args.vg, c.x, c.y, R);
		NVGpaint g = nvgRadialGradient(args.vg, c.x - R * 0.35f, c.y - R * 0.35f, R * 0.2f, R,
			nvgRGBA(0xe8, 0xc8, 0x60, 255), nvgRGBA(0x9a, 0x77, 0x1e, 255));
		nvgFillPaint(args.vg, g);
		nvgFill(args.vg);
		nvgBeginPath(args.vg); // rim
		nvgCircle(args.vg, c.x, c.y, R);
		nvgStrokeColor(args.vg, nvgRGBA(0x6b, 0x55, 0x18, 255));
		nvgStrokeWidth(args.vg, 0.25f * S);
		nvgStroke(args.vg);
		// screw slot, turned to the value angle like a knob pointer
		float norm = 0.5f;
		if (pq && pq->getMaxValue() > pq->getMinValue()) {
			norm = (pq->getValue() - pq->getMinValue()) / (pq->getMaxValue() - pq->getMinValue());
		}
		float ang = knobAngle(norm);
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, c.x - sinf(ang) * R * 0.75f, c.y + cosf(ang) * R * 0.75f);
		nvgLineTo(args.vg, c.x + sinf(ang) * R * 0.75f, c.y - cosf(ang) * R * 0.75f);
		nvgStrokeColor(args.vg, nvgRGBA(0x5d, 0x49, 0x14, 255));
		nvgStrokeWidth(args.vg, 0.35f * S);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
		// hover: cream arc from min to current value shows where the
		// 0.9-1.1 range sits on the tiny dot (nanovg angle 0 = +x, y down,
		// so the pointer angle a is drawn at a - 90 deg)
		if (hovered) {
			nvgBeginPath(args.vg);
			nvgArc(args.vg, c.x, c.y, R * 0.92f, knobAngle(0.f) - M_PI / 2.f,
				knobAngle(norm) - M_PI / 2.f, NVG_CW);
			nvgStrokeColor(args.vg, nvgRGBA(0xf5, 0xf2, 0xe8, 220));
			nvgStrokeWidth(args.vg, 0.22f * S);
			nvgStroke(args.vg);
		}
	}
};

// Karl's Boss-style knob (Dual Delay / TM2 / Clock panels): black scalloped
// skirt (rounded lobes, not straight ribs), brushed concentric metal cap,
// white pointer on the black skirt at the value angle - all three read off
// the DD hardware photo (IMG_4849); Karl: "they're Boss style".
struct MetalKnob : Knob {
	MetalKnob() {
		box.size = mm2px(Vec(16.f, 16.f));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		float R = box.size.x / 2.f;
		Vec c = box.size.div(2.f);
		// scalloped skirt: main disc plus ten lobe circles flush with the edge
		float rl = R * 0.24f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, R - rl);
		for (int i = 0; i < 10; i++) {
			float a = 2.f * M_PI * i / 10.f;
			nvgCircle(args.vg, c.x + cosf(a) * (R - rl), c.y + sinf(a) * (R - rl), rl);
		}
		nvgFillColor(args.vg, nvgRGBA(0x1b, 0x1b, 0x1b, 255));
		nvgFill(args.vg);
		// brushed cap: ~70% of the skirt (hardware cap ~11 mm on a 16 mm knob)
		float rc = R * 0.70f;
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, rc);
		NVGpaint g = nvgRadialGradient(args.vg, c.x - rc * 0.35f, c.y - rc * 0.35f, rc * 0.15f, rc,
			nvgRGBA(0xe2, 0xe6, 0xe9, 255), nvgRGBA(0x8b, 0x90, 0x96, 255));
		nvgFillPaint(args.vg, g);
		nvgFill(args.vg);
		// concentric brush grooves, alternating light/dark
		for (int k = 1; k < 8; k++) {
			nvgBeginPath(args.vg);
			nvgCircle(args.vg, c.x, c.y, rc * (float)k / 8.f);
			nvgStrokeColor(args.vg, (k % 2) ? nvgRGBA(0xa9, 0xae, 0xb3, 150)
			                                : nvgRGBA(0xf4, 0xf6, 0xf7, 150));
			nvgStrokeWidth(args.vg, 0.5f);
			nvgStroke(args.vg);
		}
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, rc);
		nvgStrokeColor(args.vg, nvgRGBA(0x60, 0x66, 0x6c, 255));
		nvgStrokeWidth(args.vg, 0.8f);
		nvgStroke(args.vg);
		// white pointer on the black skirt (hardware puts it there, not on cap)
		float ang = knobAngle(knobNorm(getParamQuantity()));
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, c.x + sinf(ang) * (rc + 0.6f), c.y - cosf(ang) * (rc + 0.6f));
		nvgLineTo(args.vg, c.x + sinf(ang) * (R - 1.0f), c.y - cosf(ang) * (R - 1.0f));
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
		float ang = knobAngle(knobNorm(getParamQuantity()));
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x + sinf(ang) * (r2 - 1.4f), c.y - cosf(ang) * (r2 - 1.4f), r2 * 0.18f);
		nvgFillColor(args.vg, nvgRGBA(0xf2, 0xf2, 0xf2, 255));
		nvgFill(args.vg);
	}
};