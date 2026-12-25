// Shared custom widgets: momentary button + lever slide switch.
// Both are ParamWidgets with null-guards on getParamQuantity() (crash lesson
// from the AD/AR round: the quantity is null while browser previews set up).
#pragma once
#include <widget/Widget.hpp>
#include <GLFW/glfw3.h>
#include <cmath>

struct TrigButton : ParamWidget {
	bool pressed = false;

	TrigButton() {
		box.size = mm2px(Vec(12.f, 12.f));
	}

	// Momentary: the param tracks the held state (1 while pressed, 0 on
	// release), so an engine can read it as a manual gate or edge-detect a
	// one-shot press. Null-guarded like the other widgets here.
	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
		if (e.action == GLFW_PRESS) {
			pressed = true;
			ParamQuantity* pq = getParamQuantity();
			if (pq) pq->setValue(1.f);
		} else if (e.action == GLFW_RELEASE) {
			pressed = false;
			ParamQuantity* pq = getParamQuantity();
			if (pq) pq->setValue(0.f);
		}
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		Vec c = box.size.div(2.f);
		float R = box.size.x / 2.f;
		nvgBeginPath(args.vg); // metal bezel
		nvgCircle(args.vg, c.x, c.y, R);
		nvgFillColor(args.vg, nvgRGBA(0x8a, 0x8d, 0x90, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg); // green cap, dips while held
		nvgCircle(args.vg, c.x, c.y + (pressed ? 0.5f : 0.f), R * (pressed ? 0.6f : 0.66f));
		nvgFillColor(args.vg, pressed ? nvgRGBA(0x2e, 0x7d, 0x32, 255) : nvgRGBA(0x4c, 0xaf, 0x50, 255));
		nvgFill(args.vg);
	}
};

// Norm slide switch for the mult's jumpers. The OFF/NORM words were too small
// to read at panel scale, so the state is carried by the black divider line
// itself: connected when norm is on, broken when off, and the link animates
// together/apart on click. The knob keeps its old size/shape/position inside
// the panel's drawn body; the widget box spans the whole divider band so the
// line and a generous click target share one widget.
struct NormSwitch : ParamWidget {
	float dispX = 0.f;  // knob position, -1..1
	float dispVel = 0.f;
	float gap = 0.f;    // half-gap of the link line, mm (6.15 = broken)
	float gapVel = 0.f;
	double lastT = 0.f;

	NormSwitch() {
		box.size = mm2px(Vec(17.1f, 3.f));
	}

	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		pq->setValue(pq->getValue() > 0.5f ? 0.f : 1.f);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		ParamQuantity* pq = getParamQuantity();
		bool on = pq && pq->getValue() > 0.5f;
		float targetX = on ? 1.f : -1.f;
		float targetGap = on ? 0.f : 6.15f;
		double t = glfwGetTime();
		if (lastT == 0.0) { dispX = targetX; gap = targetGap; lastT = t; }
		float dt = (float)(t - lastT);
		lastT = t;
		if (dt > 0.25f) dt = 0.25f;
		float rem = dt, h = 1.f / 240.f;
		while (rem > 0.f) {
			float s = rem < h ? rem : h;
			dispVel += ((targetX - dispX) * 2200.f - dispVel * 55.f) * s;
			dispX += dispVel * s;
			gapVel += ((targetGap - gap) * 2200.f - gapVel * 55.f) * s;
			gap += gapVel * s;
			rem -= s;
		}
		if (!std::isfinite(dispX) || !std::isfinite(gap) || !std::isfinite(dispVel) || !std::isfinite(gapVel) ||
		    std::fabs(dispX) > 3.f || std::fabs(gap) > 9.f) {
			dispX = targetX;
			gap = targetGap;
			dispVel = gapVel = 0.f;
		}
		float S = box.size.y / 3.f; // px per mm
		float cx = box.size.x / 2.f;
		float cy = box.size.y / 2.f;
		// link line: stubs at the edges plus a span that closes to nothing on
		// the same spring as the knob, so the connection visibly makes/breaks
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, 0.f, cy);
		nvgLineTo(args.vg, cx - gap * S, cy);
		nvgMoveTo(args.vg, cx + gap * S, cy);
		nvgLineTo(args.vg, box.size.x, cy);
		nvgStrokeColor(args.vg, nvgRGBA(0x33, 0x33, 0x33, 255));
		nvgStrokeWidth(args.vg, 0.35f * S);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
		float kx = cx + dispX * 1.3f * S;
		nvgBeginPath(args.vg); // slide knob
		nvgRoundedRect(args.vg, kx - 1.0f * S, cy - 1.2f * S, 2.0f * S, 2.4f * S, 0.5f * S);
		nvgFillColor(args.vg, nvgRGBA(0x63, 0x66, 0x69, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg); // steel face
		nvgRoundedRect(args.vg, kx - 0.75f * S, cy - 0.95f * S, 1.5f * S, 1.9f * S, 0.4f * S);
		nvgFillColor(args.vg, nvgRGBA(0xd2, 0xd5, 0xd8, 255));
		nvgFill(args.vg);
	}
};

// Karl's Saws2 slide switch: small vertical slider, squarish thumb in a
// short track. Hardware cutout is only ~2.1x the toggle body tall (Karl),
// so the track is 7.1 mm over a 3.6 mm thumb; silver house palette because
// near-black was hard to read on the cream panel. Up = engaged, matching the
// panel's "+" mark; click toggles and the thumb springs between detents.
struct SlideSwitch : ParamWidget {
	float dispPos = 0.f; // -1 (off, down) .. +1 (on, up) or (off, left)
	float dispVel = 0.f;
	double lastT = 0.f;
	bool horizontal = false; // laid on its side: on = right

	SlideSwitch() {
		box.size = mm2px(Vec(6.f, 9.f));
	}

	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return; // null-guard: quantity absent while previews set up
		pq->setValue(pq->getValue() > 0.5f ? 0.f : 1.f);
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		ParamQuantity* pq = getParamQuantity();
		bool on = pq && pq->getValue() > 0.5f;
		float target = on ? 1.f : -1.f;
		// same spring as LeverSwitch/NormSwitch: snappy travel, substeps keep
		// a hitched frame from diverging
		double t = glfwGetTime();
		if (lastT == 0.0) { dispPos = target; lastT = t; }
		float dt = (float)(t - lastT);
		lastT = t;
		if (dt > 0.25f) dt = 0.25f;
		float rem = dt, h = 1.f / 240.f;
		while (rem > 0.f) {
			float s = rem < h ? rem : h;
			dispVel += ((target - dispPos) * 2200.f - dispVel * 55.f) * s;
			dispPos += dispVel * s;
			rem -= s;
		}
		if (!std::isfinite(dispPos) || !std::isfinite(dispVel) || std::fabs(dispPos) > 1.5f) {
			dispPos = target;
			dispVel = 0.f;
		}
		float S = horizontal ? box.size.x / 9.f : box.size.y / 9.f; // px per mm
		float cx = box.size.x / 2.f;
		float cy = box.size.y / 2.f;
		if (!horizontal) {
			nvgBeginPath(args.vg); // track body
			nvgRoundedRect(args.vg, cx - 2.1f * S, cy - 3.55f * S, 4.2f * S, 7.1f * S, 1.0f * S);
			nvgFillColor(args.vg, nvgRGBA(0x7d, 0x82, 0x86, 255));
			nvgFill(args.vg);
			nvgBeginPath(args.vg); // slot
			nvgRoundedRect(args.vg, cx - 0.9f * S, cy - 2.8f * S, 1.8f * S, 5.6f * S, 0.9f * S);
			nvgFillColor(args.vg, nvgRGBA(0x3f, 0x42, 0x45, 255));
			nvgFill(args.vg);
			// squarish ribbed thumb, silver like the house metal
			float ty = cy - dispPos * 1.75f * S;
			nvgBeginPath(args.vg);
			nvgRoundedRect(args.vg, cx - 1.8f * S, ty - 1.8f * S, 3.6f * S, 3.6f * S, 0.8f * S);
			nvgFillColor(args.vg, nvgRGBA(0xd2, 0xd5, 0xd8, 255));
			nvgFill(args.vg);
			nvgBeginPath(args.vg); // ribs
			for (int i = 0; i < 3; i++) {
				float ry = ty - 1.0f * S + i * 1.0f * S;
				nvgMoveTo(args.vg, cx - 1.3f * S, ry);
				nvgLineTo(args.vg, cx + 1.3f * S, ry);
			}
			nvgStrokeColor(args.vg, nvgRGBA(0x63, 0x66, 0x69, 255));
			nvgStrokeWidth(args.vg, 0.3f * S);
			nvgStroke(args.vg);
			nvgBeginPath(args.vg); // top highlight
			nvgMoveTo(args.vg, cx - 1.2f * S, ty - 1.45f * S);
			nvgLineTo(args.vg, cx + 1.2f * S, ty - 1.45f * S);
			nvgStrokeColor(args.vg, nvgRGBA(0xf2, 0xf4, 0xf6, 255));
			nvgStrokeWidth(args.vg, 0.25f * S);
			nvgStroke(args.vg);
		}
		else {
			// laid on its side: long axis horizontal, on = thumb right
			nvgBeginPath(args.vg); // track body
			nvgRoundedRect(args.vg, cx - 3.55f * S, cy - 2.1f * S, 7.1f * S, 4.2f * S, 1.0f * S);
			nvgFillColor(args.vg, nvgRGBA(0x7d, 0x82, 0x86, 255));
			nvgFill(args.vg);
			nvgBeginPath(args.vg); // slot
			nvgRoundedRect(args.vg, cx - 2.8f * S, cy - 0.9f * S, 5.6f * S, 1.8f * S, 0.9f * S);
			nvgFillColor(args.vg, nvgRGBA(0x3f, 0x42, 0x45, 255));
			nvgFill(args.vg);
			float tx = cx + dispPos * 1.75f * S;
			nvgBeginPath(args.vg);
			nvgRoundedRect(args.vg, tx - 1.8f * S, cy - 1.8f * S, 3.6f * S, 3.6f * S, 0.8f * S);
			nvgFillColor(args.vg, nvgRGBA(0xd2, 0xd5, 0xd8, 255));
			nvgFill(args.vg);
			nvgBeginPath(args.vg); // ribs, vertical now
			for (int i = 0; i < 3; i++) {
				float rx = tx - 1.0f * S + i * 1.0f * S;
				nvgMoveTo(args.vg, rx, cy - 1.3f * S);
				nvgLineTo(args.vg, rx, cy + 1.3f * S);
			}
			nvgStrokeColor(args.vg, nvgRGBA(0x63, 0x66, 0x69, 255));
			nvgStrokeWidth(args.vg, 0.3f * S);
			nvgStroke(args.vg);
			nvgBeginPath(args.vg); // right-edge highlight
			nvgMoveTo(args.vg, tx + 1.45f * S, cy - 1.2f * S);
			nvgLineTo(args.vg, tx + 1.45f * S, cy + 1.2f * S);
			nvgStrokeColor(args.vg, nvgRGBA(0xf2, 0xf4, 0xf6, 255));
			nvgStrokeWidth(args.vg, 0.25f * S);
			nvgStroke(args.vg);
		}
	}
};

// Mini toggle switch per the hardware photos (adar_4847, IMG_4940): round
// knurled nut on the panel, thin steel bat with a ball tip, ~20 deg travel
// per side. Click cycles positions; the bat snaps to the detent with a short
// spring settle (slight overshoot) instead of teleporting.
struct LeverSwitch : ParamWidget {
	int positions = 3;
	bool flip = false;   // 2-position vertical bat: up = pos 1, down = pos 0
	float dispAng = 0.f;  // animated bat angle (radians)
	float dispVel = 0.f;
	double lastT = 0.f;

	LeverSwitch() {
		box.size = mm2px(Vec(10.f, 12.f));
	}

	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		pq->setValue(std::fmod(pq->getValue() + 1.0f, (float)positions));
	}

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		// pq can be null while a preview widget is still being set up
		ParamQuantity* pq = getParamQuantity();
		float v = pq ? pq->getValue() : 0.0f;
		// bat travel: 2-position toggles +/-20 deg, 3-position +-20 deg too;
		// flip mode (vertical sep/mux style) swings the bat fully over:
		// up = position 1, down = position 0
		float stepAng = 0.7f / (float)(positions > 1 ? positions - 1 : 1);
		float target = flip
			? (v > 0.5f ? 0.f : (float)M_PI)
			: (v - (positions - 1) * 0.5f) * stepAng;

		// spring the bat toward the detent: snappy travel, one soft bounce,
		// wiggle dead in ~0.1 s (stiff 2200 / damp 55) — anything slower reads
		// as a distracting wobble at panel scale
		double t = glfwGetTime();
		if (lastT == 0.0) { // first draw: appear already settled (patch restore)
			dispAng = target;
			lastT = t;
		}
		float dt = (float)(t - lastT);
		lastT = t;
		if (dt > 0.25f) dt = 0.25f; // long stall: catch up fast, not frame-perfect
		// fixed substeps: a hitched or throttled frame (>~43 ms) used to push
		// the explicit spring past its stability limit and diverge to inf/NaN
		// ("bat freaks out and falls off"). 1/240 s steps stay stable forever.
		float rem = dt, h = 1.f / 240.f;
		while (rem > 0.f) {
			float s = rem < h ? rem : h;
			dispVel += ((target - dispAng) * 2200.f - dispVel * 55.f) * s;
			dispAng += dispVel * s;
			rem -= s;
		}
		if (!std::isfinite(dispAng) || !std::isfinite(dispVel) || std::fabs(dispAng) > 3.5f) {
			dispAng = target; // last-resort snap, never draw a broken bat
			dispVel = 0.f;
		}
		float ang = dispAng;

		float S = box.size.y / 12.f; // px per mm (box is 10x12 mm)
		Vec piv(box.size.x * 0.5f, box.size.y * 0.62f);

		nvgBeginPath(args.vg); // knurled nut
		nvgCircle(args.vg, piv.x, piv.y, 3.2f * S);
		nvgFillColor(args.vg, nvgRGBA(0x8f, 0x92, 0x95, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, piv.x, piv.y, 2.4f * S);
		nvgFillColor(args.vg, nvgRGBA(0xc2, 0xc5, 0xc8, 255));
		nvgFill(args.vg);

		Vec dir(sinf(ang), -cosf(ang));
		Vec tip = piv + dir * (6.75f * S); // head-on view: stalk reads 10% shorter
		nvgBeginPath(args.vg); // bat outline
		nvgMoveTo(args.vg, piv.x, piv.y);
		nvgLineTo(args.vg, tip.x, tip.y);
		nvgStrokeColor(args.vg, nvgRGBA(0x63, 0x66, 0x69, 255));
		nvgStrokeWidth(args.vg, 2.2f * S);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
		nvgBeginPath(args.vg); // bat core
		nvgMoveTo(args.vg, piv.x, piv.y);
		nvgLineTo(args.vg, tip.x, tip.y);
		nvgStrokeColor(args.vg, nvgRGBA(0xd2, 0xd5, 0xd8, 255));
		nvgStrokeWidth(args.vg, 1.2f * S);
		nvgStroke(args.vg);
		nvgBeginPath(args.vg); // ball tip
		nvgCircle(args.vg, tip.x, tip.y, 1.5f * S);
		nvgFillColor(args.vg, nvgRGBA(0xc9, 0xcc, 0xcf, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg); // tip highlight
		nvgCircle(args.vg, tip.x - 0.45f * S, tip.y - 0.45f * S, 0.5f * S);
		nvgFillColor(args.vg, nvgRGBA(0xf2, 0xf4, 0xf6, 255));
		nvgFill(args.vg);

		nvgBeginPath(args.vg); // pivot screw
		nvgCircle(args.vg, piv.x, piv.y, 0.9f * S);
		nvgFillColor(args.vg, nvgRGBA(0x4c, 0x4f, 0x52, 255));
		nvgFill(args.vg);
	}
};