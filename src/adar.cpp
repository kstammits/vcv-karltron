// karltron AD/AR — 555-style envelope generator (karltron.com/ad-ar)
// Hardware (photo IMG_4847 + ModularGrid render + Karl's corrections):
// 4HP; green manual button on top; red LED under it; 3-position gate/mute/trig
// switch (center = mute); A knob (green) and D knob (red); envelope-length
// switch (left = normal caps, right = double length, thin envelope symbols);
// In (gate) jack; Out + and Out - jacks; snail bottom.
// Karl's switch spec (Dec 22):
//   - gate:   trigger completes the cycle, holds at full while In is high
//             (keyboard sustain); In low mid-rise releases from there.
//             The manual button is a momentary gate: hold it and the
//             envelope holds open, release and it falls (Karl, Dec 24 -
//             it was a latch until he asked for a real button)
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
		TRIG_PARAM, // manual button; param = held state, widget clears on release
		PARAMS_LEN
	};
	enum InputId { GATE_INPUT, INPUTS_LEN };
	enum OutputId { POS_OUTPUT, NEG_OUTPUT, OUTPUTS_LEN };
	enum LightId { ENV_LIGHT, LIGHTS_LEN };

	float env = 0.0f;
	int stage = 0; // 0 idle, 1 rise, 2 fall, 3 hold (gate position)
	bool trigBtn = false; // button-fired cycle finishes on its own, no gate
	bool gatePrev = false;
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
		// the param is the held state itself (TrigButton clears it on
		// release), so nothing to consume - gate mode reads it as a gate
		bool btn = params[TRIG_PARAM].getValue() > 0.5f;
		bool btnEdge = btn && !btnPrev;
		btnPrev = btn;
		gatePrev = gateHigh;

		int gsw = (int)std::round(params[GATE_PARAM].getValue());
		float lenMul = params[LEN_PARAM].getValue() > 0.5f ? 2.0f : 1.0f;

		// gate position: the manual button is a momentary gate - held, it
		// holds the envelope open; released, the envelope falls (Karl, Dec 24;
		// it latched until he asked for a real button). trig keeps the button
		// a one-shot pluck; mute disconnects it entirely.
		bool held = gateHigh || (gsw == 0 && btn);

		if (gsw == 1) {
			// mute: In trigger and button disconnected; envelope and LED dead
			stage = 0;
			trigBtn = false;
			env = 0.0f;
		} else {
			// fire: In edge, or the button - level-held in gate position (a
			// manual gate), one-shot per press in trig position
			if (edge || (gsw == 0 ? btn : btnEdge)) {
				stage = 1;
				trigBtn = gsw == 2 && btnEdge; // trig pluck completes on its own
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
						stage = 3; // gate: hold at full while In or button held
						trigBtn = false;
					} else {
						stage = 2; // trig + button cycles fall right away
					}
				} else if (!held && !trigBtn) {
					stage = 2; // released mid-rise: fall from here
				}
			} else if (stage == 3) {
				if (!held) stage = 2; // In low AND button released: release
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
		setPanel(createKarltronPanel("adar"));
		// snail brand mark, bottom (texture widget; Rack SVG ignores <image>)
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(0.86f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// manual gate/trig button, top
		addParam(createParamCentered<TrigButton>(mm2px(Vec(10.16f, 18.f)), module, ADAR::TRIG_PARAM));

		addChild(createLightCentered<MediumLight<RedLight>>(mm2px(Vec(10.16f, 30.f)), module, ADAR::ENV_LIGHT));

		// gate / mute / trig switch, top row
		addParam(createParamCentered<LeverSwitch>(mm2px(Vec(10.16f, 41.f)), module, ADAR::GATE_PARAM));

		// A (green) and D (red) knobs, per his panel photo.
		// Centers 59.5/78.5: lower half lifted 2.5mm as a block (Dec 23
		// reflow so the - jack clears the snail like the hw photo); art
		// keeps the approved offsets — 0/+ scales at 68/87 below each
		// knob, A/D letters at 55.5/74.5 upper-left, clear of the rim.
		KarlKnob* a = createParamCentered<KarlKnob>(mm2px(Vec(10.16f, 59.5f)), module, ADAR::A_PARAM);
		addParam(a);
		a->setCol(KCOL_GREEN);
		KarlKnob* d = createParamCentered<KarlKnob>(mm2px(Vec(10.16f, 78.5f)), module, ADAR::D_PARAM);
		addParam(d);
		d->setCol(KCOL_RED);

		// envelope-length switch (normal / double caps); SDK Switch renders
		// nothing visible here, so it gets the same lever widget, 2 positions.
		// y 91 (below the baked envelope symbols at 87.1-89.1); the bat
		// points up, so the knob lift keeps tip clear of the D rim.
		LeverSwitch* len = createParamCentered<LeverSwitch>(mm2px(Vec(10.16f, 91.f)), module, ADAR::LEN_PARAM);
		addParam(len);
		len->positions = 2;

		// jack column per hw photo (- jack clear of the snail with a gap):
		// 97 / 105 / 113, 8mm apart; whole lower half lifted 2.5mm as a
		// block so knobs keep their approved scale/letter offsets
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(10.16f, 97.f)), module, ADAR::GATE_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.16f, 105.f)), module, ADAR::POS_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.16f, 113.f)), module, ADAR::NEG_OUTPUT));
	}
};

Model* modelAdar = createModel<ADAR, ADARWidget>("ad-ar");