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

	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
		if (e.action == GLFW_PRESS) {
			pressed = true;
			ParamQuantity* pq = getParamQuantity();
			if (pq) pq->setValue(1.f);
		} else if (e.action == GLFW_RELEASE) {
			pressed = false;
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

// Lever slide switch; click cycles positions. `positions` defaults to 3.
struct LeverSwitch : ParamWidget {
	int positions = 3;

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
		Vec c = box.size.div(2.f);
		float R = box.size.x / 2.f;
		nvgBeginPath(args.vg); // bezel
		nvgRoundedRect(args.vg, c.x - R * 0.55f, c.y - R * 0.95f, R * 1.1f, R * 1.9f, R * 0.3f);
		nvgFillColor(args.vg, nvgRGBA(0x9a, 0x9d, 0xa0, 255));
		nvgFill(args.vg);
		// pq can be null while a preview widget is still being set up
		ParamQuantity* pq = getParamQuantity();
		float v = pq ? pq->getValue() : 0.0f;
		float ang = (v - (positions - 1) * 0.5f) * 0.61f; // -35 deg .. +35 deg
		nvgBeginPath(args.vg); // lever
		nvgMoveTo(args.vg, c.x, c.y);
		nvgLineTo(args.vg, c.x + sinf(ang) * R * 0.95f, c.y - cosf(ang) * R * 0.95f);
		nvgStrokeColor(args.vg, nvgRGBA(0xc8, 0xcb, 0xce, 255));
		nvgStrokeWidth(args.vg, R * 0.22f);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
		nvgBeginPath(args.vg); // pivot
		nvgCircle(args.vg, c.x, c.y, R * 0.18f);
		nvgFillColor(args.vg, nvgRGBA(0x60, 0x63, 0x66, 255));
		nvgFill(args.vg);
	}
};