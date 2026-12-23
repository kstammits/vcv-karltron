// karltron Dual Delay — 12HP, two PT2399-style digital delays (karltron.com/dual-delay)
// Hardware: analog controls + PT2399 chips, opamp crossfaders for dry/wet and
// A-B pan; LEDs per delay clip the runaway feedback (self-oscillation at high
// sustain is part of the character). Time law measured by Karl: ~40 ms CCW,
// ~440 ms noon, ~1200 ms CW.
// Panel per the hardware photo (IMG_4849): 2x3 knob grid (time/bright/sustain
// per ch) + dry-wet and A-B crossfader knobs on the right; in / sep-switch /
// in-B jacks on one row, out A / out B on the row below, mix at the right.
// Hardware has five jacks; the dry/wet knob blends per channel onto the A and
// B output jacks (no separate sum jack, matching the panel).
// sep switch: vertical bat, sep up / mux down (value 0 = mux, inputs summed;
// 1 = sep, each input feeds its own delay).
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include <vector>
#include <cmath>

struct DelayLine {
	std::vector<float> buf;
	int w = 0;

	void init(float sampleRate) {
		buf.assign((size_t)(sampleRate * 1.4f), 0.f);
		w = 0;
	}

	void write(float v) {
		buf[w] = v;
		w = (w + 1) % (int)buf.size();
	}

	float readMs(float ms, float sampleRate) {
		float n = ms * 0.001f * sampleRate;
		int len = (int)buf.size();
		int i0 = (int)(((w - 1 - (int)n) % len) + len) % len;
		int i2 = (i0 + 1) % len;
		float f = n - (float)(int)n;
		return buf[i0] * (1.f - f) + buf[i2] * f;
	}
};

struct DualDelay : Module {
	enum ParamId {
		TIME_A, TIME_B,
		BRIGHT_A, BRIGHT_B,
		SUST_A, SUST_B,
		DWET, ABPAN,
		SEP_SWITCH, // 0 = m (mix inputs), 1 = x (separate)
		PARAMS_LEN
	};
	enum InputId { IN_INPUT, INB_INPUT, INPUTS_LEN };
	enum OutputId { A_OUTPUT, B_OUTPUT, MIX_OUTPUT, OUTPUTS_LEN };
	enum LightId { LED_A, LED_B, LIGHTS_LEN };

	DelayLine dA, dB;
	float lpA = 0.f, lpB = 0.f; // bright one-poles on the feedback path
	bool initDone = false;

	DualDelay() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(TIME_A, 0.f, 1.f, 0.5f, "Delay A time (40 .. 1200 ms)");
		configParam(TIME_B, 0.f, 1.f, 0.5f, "Delay B time (40 .. 1200 ms)");
		configParam(BRIGHT_A, 0.f, 1.f, 0.5f, "Delay A brightness");
		configParam(BRIGHT_B, 0.f, 1.f, 0.5f, "Delay B brightness");
		configParam(SUST_A, 0.f, 1.f, 0.f, "Delay A sustain / feedback");
		configParam(SUST_B, 0.f, 1.f, 0.f, "Delay B sustain / feedback");
		configParam(DWET, 0.f, 1.f, 0.5f, "Dry / wet");
		configParam(ABPAN, 0.f, 1.f, 0.5f, "A - B pan");
		configSwitch(SEP_SWITCH, 0.f, 1.f, 0.f, "Input switch (m mix / x separate)");
		configInput(IN_INPUT, "In");
		configInput(INB_INPUT, "In B");
		configOutput(A_OUTPUT, "A");
		configOutput(B_OUTPUT, "B");
		configOutput(MIX_OUTPUT, "Mix (wet sum)");
	}

	// Karl's measured time law: 40 ms at CCW, 440 at noon, ~1200 at CW
	static float timeMs(float p) {
		if (p <= 0.5f) return 40.f * std::pow(11.f, p); // 40 -> 440
		return 440.f * std::pow(2.73f, (p - 0.5f) * 2.f); // 440 -> ~1200
	}

	void process(const ProcessArgs& args) override {
		float sr = args.sampleRate;
		if (!initDone) {
			dA.init(sr);
			dB.init(sr);
			initDone = true;
		}

		float in = inputs[IN_INPUT].getVoltage();
		float inb = inputs[INB_INPUT].getVoltage();
		bool sep = params[SEP_SWITCH].getValue() > 0.5f;
		float feedA = sep ? in : in + inb;
		float feedB = sep ? inb : in + inb;

		// channel A
		float outA = dA.readMs(timeMs(params[TIME_A].getValue()), sr);
		float alpha = 0.05f + params[BRIGHT_A].getValue() * 0.6f; // one-pole coeff
		lpA += alpha * (outA - lpA);
		dA.write(feedA + lpA * params[SUST_A].getValue() * 0.95f);

		// channel B
		float outB = dB.readMs(timeMs(params[TIME_B].getValue()), sr);
		float beta = 0.05f + params[BRIGHT_B].getValue() * 0.6f;
		lpB += beta * (outB - lpB);
		dB.write(feedB + lpB * params[SUST_B].getValue() * 0.95f);

		float pan = params[ABPAN].getValue();
		float wet = outA * (1.f - pan) + outB * pan;
		float dw = params[DWET].getValue();

		// hardware has no sum jack: the dry/wet knob blends each channel's dry
		// feed onto that channel's output jack
		outputs[A_OUTPUT].setVoltage(feedA * (1.f - dw) + outA * dw);
		outputs[B_OUTPUT].setVoltage(feedB * (1.f - dw) + outB * dw);
		outputs[MIX_OUTPUT].setVoltage(wet);

		lights[LED_A].setSmoothBrightness(std::min(1.f, std::fabs(outA) * 0.5f + std::fabs(feedA) * 0.3f), args.sampleTime);
		lights[LED_B].setSmoothBrightness(std::min(1.f, std::fabs(outB) * 0.5f + std::fabs(feedB) * 0.3f), args.sampleTime);
	}
};

struct DualDelayWidget : ModuleWidget {
	DualDelayWidget(DualDelay* module) : ModuleWidget(module) {
		setPanel(createPanel(asset::plugin(pluginInstance, "res/dualdelay.svg")));

		// knob grid: left = A, middle = B, right column = the two crossfaders
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(13.f, 24.f)), module, DualDelay::TIME_A));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(31.f, 24.f)), module, DualDelay::TIME_B));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(50.f, 34.f)), module, DualDelay::DWET));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(13.f, 52.f)), module, DualDelay::BRIGHT_A));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(31.f, 52.f)), module, DualDelay::BRIGHT_B));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(50.f, 64.f)), module, DualDelay::ABPAN));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(13.f, 80.f)), module, DualDelay::SUST_A));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(31.f, 80.f)), module, DualDelay::SUST_B));

		addChild(createLightCentered<MediumLight<YellowLight>>(mm2px(Vec(13.f, 68.f)), module, DualDelay::LED_A));
		addChild(createLightCentered<MediumLight<YellowLight>>(mm2px(Vec(31.f, 68.f)), module, DualDelay::LED_B));

		// jack zone per the hardware photo: jacks sit in the knob columns
		// (in under time/bright/sustain A, inB under the B column), vertical
		// sep/mux bat between the inputs, out row below, mix under the right
		// column (dry wet / A-B knobs)
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(13.f, 94.f)), module, DualDelay::IN_INPUT));
		LeverSwitch* sep = createParamCentered<LeverSwitch>(mm2px(Vec(22.f, 97.5f)), module, DualDelay::SEP_SWITCH);
		addParam(sep);
		sep->positions = 2;
		sep->flip = true; // sep up / mux down, like the panel labels
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(31.f, 94.f)), module, DualDelay::INB_INPUT));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(13.f, 107.f)), module, DualDelay::A_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(31.f, 107.f)), module, DualDelay::B_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(50.f, 100.5f)), module, DualDelay::MIX_OUTPUT));

		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(19.1f, 115.7f));
		sn->box.size = mm2px(Vec(22.2f, 12.2f));
		addChild(sn);
	}
};

Model* modelDualDelay = createModel<DualDelay, DualDelayWidget>("dual-delay");