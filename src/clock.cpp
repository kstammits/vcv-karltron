// karltron Clock - the "ComplexClock" (karltron.com/clock).
// Free-running master clock plus a switchable divider chain, per the
// hardware: NE555 astable (coarse/fine tempo knobs, audio-rate capable),
// CD4013 flipflop for x2, CD4017-style decoded pulses for the last two.
// Three SPDT switches like the panel: master on/off (the 555 is normaled
// to the in jack, so off cuts BOTH sources and silences everything), the
// source switch routes either the x1 or the x2 output into the counter,
// and the x3 switch only swaps the count (every 3rd | every 5th counted
// edge - the chain never stops). A patched in-jack clock replaces the 555
// (the normal breaks at the jack); a discrete Schmitt trigger turns soft
// triangles into hard squares. States: source x1 -> 1,2,3,6 / 1,2,5,10;
// source x2 -> 1,2,6,12 / 1,2,10,20. Outputs ~10 V (hardware ~11 V
// through 1k); four green LEDs flash in time, like the board's.
#include "plugin.hpp"
#include "knob.hpp"
#include "switches.hpp"
#include "snail.hpp"

struct Clock : Module {
	enum ParamId {
		COARSE_PARAM,
		FINE_PARAM,
		OFF_PARAM, // 0 = off (cuts the 555 and the in jack), 1 = run
		SRC_PARAM, // counter feed: 0 = x2 output, 1 = x1 output
		X3_PARAM,  // count: 0 = every 5th, 1 = every 3rd
		PARAMS_LEN
	};
	enum InputId {
		IN_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		X1_OUT,
		X2_OUT,
		X3_OUT,
		X5_OUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LED_X1,
		LED_X2,
		LED_X3,
		LED_X5,
		LIGHTS_LEN
	};

	float phase = 0.f;   // master phase 0..1, wraps on each beat
	bool sq = false;     // master square level
	bool s2 = false;      // x2 flipflop state
	bool srcPrev = false; // last level of the selected counter source
	int c3 = 0;           // divider counter toward x3
	bool p3 = false;     // x3 pulse, one source period wide
	int c4 = 0;          // counts x3 pulses; x5 fires on alternate ones
	bool p4 = false;
	float sch = 0.f;     // Schmitt output on the in jack
	bool schPrev = false;
	bool p3Prev = false; // last x3 pulse level, for x5 alternation (per
	                     // instance: a function-local static used to be
	                     // shared by every Clock in the patch)

	Clock() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(COARSE_PARAM, 0.f, 1.f, 0.3f, "Coarse tempo (0.2 Hz .. ~400 Hz)");
		configParam(FINE_PARAM, 0.f, 1.f, 0.5f, "Fine tempo (x0.5 .. x1.5 around coarse)");
		configSwitch(OFF_PARAM, 0.f, 1.f, 1.f, "Master on/off (off cuts the 555 and the in jack)");
		configSwitch(SRC_PARAM, 0.f, 1.f, 1.f, "Counter source (up = x1 output, down = x2 output)");
		configSwitch(X3_PARAM, 0.f, 1.f, 1.f, "Counter count (up = every 3rd, down = every 5th)");
		configInput(IN_INPUT, "Clock in / tempo CV (Schmitt-squared)");
		configOutput(X1_OUT, "x1 (master)");
		configOutput(X2_OUT, "x2 (half of x1)");
		configOutput(X3_OUT, "x3 (3rd or 5th of the source)");
		configOutput(X5_OUT, "x5 (half of x3)");
	}

	void process(const ProcessArgs& args) override {
		// discrete Schmitt on the in jack: soft triangles in, hard square out
		// (3.5 V up / 1.5 V down handles 0..10 clocks and +/-5 triangles alike)
		float v = inputs[IN_INPUT].getVoltage();
		if (sch < 0.5f && v > 3.5f) sch = 1.f;
		else if (sch > 0.5f && v < 1.5f) sch = 0.f;
		bool inRise = sch > 0.5f && !schPrev;
		schPrev = sch > 0.5f;

		// master off cuts both sources: everything freezes silent
		if (params[OFF_PARAM].getValue() < 0.5f) {
			for (int k = 0; k < OUTPUTS_LEN; k++) outputs[k].setVoltage(0.f);
			for (int k = 0; k < LIGHTS_LEN; k++) lights[k].setBrightness(0.f);
			return;
		}

		bool fifth = params[X3_PARAM].getValue() < 0.5f;
		bool beat = false;
		if (inputs[IN_INPUT].isConnected()) {
			// a patched clock replaces the 555: the normal breaks at the jack
			sq = sch > 0.5f;
			beat = inRise;
		} else {
			// empty jack: the normaled 555 free-runs
			phase += 0.2f * std::pow(2.f, 11.f * params[COARSE_PARAM].getValue())
				* (0.5f + params[FINE_PARAM].getValue()) * args.sampleTime;
			if (phase >= 1.f) {
				phase -= 1.f;
				beat = true;
			}
			sq = phase < 0.5f;
		}

		if (beat) s2 = !s2; // the 4013 halves x1
		// the source switch routes the x1 or the x2 output into the counter;
		// the x3 switch only swaps the count, so the chain never stops
		bool srcHigh = params[SRC_PARAM].getValue() > 0.5f ? sq : s2;
		if (srcHigh && !srcPrev) {
			if (++c3 >= (fifth ? 5 : 3)) {
				c3 = 0;
				p3 = true;
			} else {
				p3 = false;
			}
		}
		srcPrev = srcHigh;
		// x5 = half of x3: fires on alternate x3 pulses, same width
		if (p3 && !p3Prev) c4++;
		p3Prev = p3;
		p4 = p3 && (c4 % 2 == 1);

		outputs[X1_OUT].setVoltage(sq ? 10.f : 0.f);
		outputs[X2_OUT].setVoltage(s2 ? 10.f : 0.f);
		outputs[X3_OUT].setVoltage(p3 ? 10.f : 0.f);
		outputs[X5_OUT].setVoltage(p4 ? 10.f : 0.f);
		// LEDs flash in time; a short smoothing keeps audio-rate clocking a
		// steady glow instead of a per-sample strobe
		lights[LED_X1].setSmoothBrightness(sq ? 1.f : 0.f, 0.04f);
		lights[LED_X2].setSmoothBrightness(s2 ? 1.f : 0.f, 0.04f);
		lights[LED_X3].setSmoothBrightness(p3 ? 1.f : 0.f, 0.04f);
		lights[LED_X5].setSmoothBrightness(p4 ? 1.f : 0.f, 0.04f);
	}
};

struct ClockWidget : ModuleWidget {
	ClockWidget(Clock* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/clock.svg")));

		// staggered metal-top knobs, the hardware's silver-capped pair
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(10.5f, 40.f)), module, Clock::COARSE_PARAM));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(20.f, 57.f)), module, Clock::FINE_PARAM));

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.62f, 22.f)), module, Clock::IN_INPUT));
		LeverSwitch* off = createParamCentered<LeverSwitch>(mm2px(Vec(21.5f, 21.f)), module, Clock::OFF_PARAM);
		addParam(off);
		off->positions = 2;
		off->flip = true; // up = run, down = off (cuts both sources)

		// four rows of out jack + green LED + x label, per the panel photo
		const float ys[4] = {72.f, 86.f, 100.f, 114.f};
		for (int k = 0; k < 4; k++) {
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.62f, ys[k])), module, Clock::X1_OUT + k));
			addChild(createLightCentered<MediumLight<GreenLight>>(mm2px(Vec(17.2f, ys[k])), module, Clock::LED_X1 + k));
		}
		LeverSwitch* src = createParamCentered<LeverSwitch>(mm2px(Vec(22.5f, 79.f)), module, Clock::SRC_PARAM);
		addParam(src);
		src->positions = 2;
		src->flip = true; // up = x1 output feeds the counter, down = x2
		LeverSwitch* x3 = createParamCentered<LeverSwitch>(mm2px(Vec(22.5f, 107.f)), module, Clock::X3_PARAM);
		addParam(x3);
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(9.6f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);
		x3->positions = 2;
		x3->flip = true; // up = 3rd, down = 5th

	}
};

Model* modelClock = createModel<Clock, ClockWidget>("clock");