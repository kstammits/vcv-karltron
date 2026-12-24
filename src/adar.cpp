// karltron AD/AR — 555-style envelope generator (karltron.com/ad-ar)
// Hardware (photo IMG_4847 + ModularGrid render + Karl's corrections):
// 4HP; green manual button on top; red LED under it; 3-position gate/mute/trig
// switch (center = mute); A knob (green) and D knob (red); envelope-length
// switch (left = normal caps, right = double length, thin envelope symbols);
// In (gate) jack; Out + and Out - jacks; snail bottom.
// Karl's switch spec (Dec 22):
//   - gate:   trigger completes the cycle, holds at full while In is high
//             (keyboard sustain); In low mid-rise releases from there.
//             The manual button latches the envelope open: each click toggles
//             a held gate so it sustains with no gate cable (Karl, Dec 23)
//   - mute:   disconnects the In trigger AND the button; LED stays dark
//   - trig:   rises only while In is high, then immediately falls — a pluck
//             regardless of gate length (button fires the same pluck)
//   - attack 1 ms .. 4 s, decay/release 1 ms .. 8 s; length switch doubles both
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include <GLFW/glfw3.h> // onButton action constants
#include <cmath>

struct ADAR : Module {
	enum ParamId {
		A_PARAM,
		D_PARAM,
		LEN_PARAM,  // 0 = normal caps, 1 = double-length envelope
		GATE_PARAM, // 0 = gate, 1 = mute, 2 = trig
		TRIG_PARAM, // manual button; module clears it after firing
		PARAMS_LEN
	};
	enum InputId { GATE_INPUT, INPUTS_LEN };
	enum OutputId { POS_OUTPUT, NEG_OUTPUT, OUTPUTS_LEN };
	enum LightId { ENV_LIGHT, LIGHTS_LEN };

	float env = 0.0f;
	int stage = 0; // 0 idle, 1 rise, 2 fall, 3 hold (gate position)
	bool trigBtn = false; // button-fired cycle finishes on its own, no gate
	bool gatePrev = false;
	bool latch = false;   // gate mode: button latches the envelope open
	bool btnPrev = false; // button edge detection

	ADAR() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(A_PARAM, 0.f, 1.f, 0.35f, "Attack (1 ms .. 4 s)");
		configParam(D_PARAM, 0.f, 1.f, 0.35f, "Decay / release (1 ms .. 8 s)");
		configSwitch(LEN_PARAM, 0.f, 1.f, 0.f, "Envelope length (normal / double)");
		configSwitch(GATE_PARAM, 0.f, 2.f, 0.f, "Gate switch (gate / mute / trig)");
		configParam(TRIG_PARAM, 0.f, 1.f, 0.f, "Manual trigger (button)");
		configInput(GATE_INPUT, "Gate (hold / retrigger)");
		configOutput(POS_OUTPUT, "Out + (0 .. 10 V)");
		configOutput(NEG_OUTPUT, "Out - (0 .. -10 V)");
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;

		bool gateHigh = inputs[GATE_INPUT].getVoltage() > 1.0f;
		bool edge = gateHigh && !gatePrev;
		bool btn = params[TRIG_PARAM].getValue() > 0.5f;
		if (btn) params[TRIG_PARAM].setValue(0.f); // consume the press
		bool btnEdge = btn && !btnPrev;
		btnPrev = btn;
		gatePrev = gateHigh;

		int gsw = (int)std::round(params[GATE_PARAM].getValue());
		float lenMul = params[LEN_PARAM].getValue() > 0.5f ? 2.0f : 1.0f;

		// gate position: the manual button latches the envelope open - each
		// click toggles a held gate (Karl: "hold open when I click it in"), so
		// the envelope sustains at full until the button is clicked again. trig
		// keeps the button a one-shot pluck; mute disconnects it entirely.
		if (gsw == 0) {
			if (btnEdge) latch = !latch;
		} else {
			latch = false;
		}
		bool held = gateHigh || latch; // In gate OR the latched button

		if (gsw == 1) {
			// mute: In trigger and button disconnected; envelope and LED dead
			stage = 0;
			trigBtn = false;
			env = 0.0f;
		} else {
			if (edge || btn) {
				stage = 1;
				trigBtn = gsw != 0 && btn; // trig button pluck rises to full
			}
			if (gsw == 0 && (stage == 0 || stage == 2) && held) {
				stage = 1; // gate position is level-sensitive: held rises
				trigBtn = false;
			}

			// knob laws from the hardware caps: fast max ~4 s, slow ~2x that;
			// the length switch doubles the envelope (both caps)
			float ta = 0.001f * std::pow(4000.0f, params[A_PARAM].getValue()) * lenMul;
			float td = 0.001f * std::pow(8000.0f, params[D_PARAM].getValue()) * lenMul;

			if (stage == 1) {
				env += dt / ta;
				if (env >= 1.0f) {
					env = 1.0f;
					if (gsw == 0 && held) {
						stage = 3; // gate: hold at full while In or latch held
						trigBtn = false;
					} else {
						stage = 2; // trig + button cycles fall right away
					}
				} else if (!held && !trigBtn) {
					stage = 2; // released mid-rise: fall from here
				}
			} else if (stage == 3) {
				if (!held) stage = 2; // In low AND latch off: release
			} else if (stage == 2) {
				env -= dt / td;
				if (env <= 0.0f) {
					env = 0.0f;
					stage = 0;
					trigBtn = false;
				}
			}
		}

		float v = env * 10.0f;
		outputs[POS_OUTPUT].setVoltage(v);
		outputs[NEG_OUTPUT].setVoltage(-v);
		// LED brightness follows the envelope, not a binary on/off
		lights[ENV_LIGHT].setSmoothBrightness(env, args.sampleTime);
	}
};

struct ADARWidget : ModuleWidget {
	ADARWidget(ADAR* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/adar.svg")));

		// manual gate/trig button, top
		addParam(createParamCentered<TrigButton>(mm2px(Vec(10.16f, 18.f)), module, ADAR::TRIG_PARAM));

		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(10.16f, 30.f)), module, ADAR::ENV_LIGHT));

		// gate / mute / trig switch, top row
		addParam(createParamCentered<LeverSwitch>(mm2px(Vec(10.16f, 41.f)), module, ADAR::GATE_PARAM));

		// A (green) and D (red) knobs, per his panel photo.
		// Centers 62/81 (not 57/76): panel art puts the 0/+ scales at
		// y 70.5/89.5 just below each knob and the A/D letters at 58/77
		// upper-left, clear of the knob rim — at 57/76 the knobs ate both.
		KarlKnob* a = createParamCentered<KarlKnob>(mm2px(Vec(10.16f, 62.f)), module, ADAR::A_PARAM);
		addParam(a);
		a->setCol(KCOL_GREEN);
		KarlKnob* d = createParamCentered<KarlKnob>(mm2px(Vec(10.16f, 81.f)), module, ADAR::D_PARAM);
		addParam(d);
		d->setCol(KCOL_RED);

		// envelope-length switch (normal / double caps); SDK Switch renders
		// nothing visible here, so it gets the same lever widget, 2 positions.
		// y 93.5 (below the baked envelope symbols at 89.6-91.6): at 89 the
		// nut+bat overlapped the D knob's rim once the knobs moved to 62/81.
		LeverSwitch* len = createParamCentered<LeverSwitch>(mm2px(Vec(10.16f, 93.5f)), module, ADAR::LEN_PARAM);
		addParam(len);
		len->positions = 2;

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(10.16f, 100.5f)), module, ADAR::GATE_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.16f, 109.5f)), module, ADAR::POS_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.16f, 118.5f)), module, ADAR::NEG_OUTPUT));

		// snail brand mark, bottom (texture widget; Rack SVG ignores <image>)
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(2.8f, 118.6f));
		sn->box.size = mm2px(Vec(17.5f, 9.6f));
		addChild(sn);
	}
};

Model* modelAdar = createModel<ADAR, ADARWidget>("ad-ar");