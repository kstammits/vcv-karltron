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
// The clip LED sits IN SERIES with the feedback path: its ~2.7 V forward drop
// clips the positive swing and the reverse side clips early, so mad runaway
// feedback gets the hardware's asymmetric squash (tone "color" set by Vf).
// Below the knee the feedback is untouched; at high sustain the knob range
// walks straight into it.
// Volume chain (Karl): the passive input mux loses level to the unpatched
// jack and the PT2399 headroom is a fraction of Eurorack's swing; the digital
// render fixes both - dry unity, chip domain 0.5 in / 2.0 out make-up, lossy
// mux average instead of a hot sum.
// sep switch: vertical bat, sep up / mux down (value 0 = mux, inputs summed;
// 1 = sep, each input feeds its own delay).
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include <vector>
#include <cmath>

// LED-in-series feedback clip (Karl): the LED only bites near the chip's
// headroom (runaway territory), never at playing level. Above a knee it
// COMPRESSES (slope < 1), asymmetric per hardware: forward knee at the
// Vf-limited top, reverse side a touch earlier. Knees sit ABOVE the loop's
// peak swing (~2.4 V at full sustain + hot input): knees inside the swing
// lock the loop into a limit-cycle buzz - laser noises, no repeats (2.6.17).
// (2.6.14 fixed the earlier reverse knee at -1 V with slope > 1.)
static float ledFb(float v) {
	const float p = 2.6f, n = -2.4f; // chip-domain knees (HEAD = 0.5 of +-5 V)
	if (v > p) return p + std::tanh((v - p) * 0.35f) * 0.9f;
	if (v < n) return n - std::tanh((n - v) * 0.5f) * 0.7f;
	return v;
}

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
	float lpA = 0.f, lpB = 0.f; // bright one-poles on the feedback
	float ledSmA = 0.f, ledSmB = 0.f; // audio-presence LED states path
	bool initDone = false;

	DualDelay() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(TIME_A, 0.f, 1.f, 0.333f, "Delay A time (40 .. 1200 ms)");
		configParam(TIME_B, 0.f, 1.f, 0.333f, "Delay B time (40 .. 1200 ms)");
		configParam(BRIGHT_A, 0.f, 1.f, 0.7f, "Delay A brightness");
		configParam(BRIGHT_B, 0.f, 1.f, 0.7f, "Delay B brightness");
		configParam(SUST_A, 0.f, 1.f, 0.65f, "Delay A sustain / feedback");
		configParam(SUST_B, 0.f, 1.f, 0.75f, "Delay B sustain / feedback");
		configParam(DWET, 0.f, 1.f, 0.5f, "Mix out: dry (A) to wet mix");
		configParam(ABPAN, 0.f, 1.f, 0.5f, "Wet A - B on mix out");
		configSwitch(SEP_SWITCH, 0.f, 1.f, 0.f, "Input switch (m mix / x separate)");
		configInput(IN_INPUT, "In");
		configInput(INB_INPUT, "In B");
		configOutput(A_OUTPUT, "A");
		configOutput(B_OUTPUT, "B");
		configOutput(MIX_OUTPUT, "Mix (wet sum)");
	}

	// Karl's measured time law: 40 ms at CCW, 440 at noon, ~1200 at CW.
	// Lower half uses 121 (= 11^2): the exponent spans half the knob, so
	// noon lands on 440 and the two branches meet. (11 gave 133 at noon -
	// a cliff at mid-knob: laser noises on drag, dead lower range. 2.6.18.)
	static float timeMs(float p) {
		if (p <= 0.5f) return 40.f * std::pow(121.f, p); // 40 -> 440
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
		// hardware volume chain (Karl): passive mux loses level to the
		// unpatched jack, and the PT2399 only takes a fraction of Eurorack's
		// swing (scaled down in, back up out). Digital render fixes both:
		// the chip lives in its headroom domain (HEAD in, MAKEUP out), and
		// the mux sum is a lossy average, not a hot +.
		// In mux mode the mux precedes the dry tap too: both stacks take dry
		// from the same mix, so the A and B outs match (Karl).
		const float MUX = 0.7f, HEAD = 0.5f, MAKEUP = 2.0f;
		float mix = in + inb;
		float srcA = sep ? in : mix * MUX; // dry and feed taps share the source
		float srcB = sep ? inb : mix * MUX;
		float dryA = srcA, dryB = srcB;
		float feedA = srcA * HEAD, feedB = srcB * HEAD;

		// channel A
		float outA = dA.readMs(timeMs(params[TIME_A].getValue()), sr);
		float alpha = 0.05f + params[BRIGHT_A].getValue() * 0.6f; // one-pole coeff
		lpA += alpha * (outA - lpA);
		dA.write(feedA + ledFb(lpA * params[SUST_A].getValue() * 0.95f));

		// channel B
		float outB = dB.readMs(timeMs(params[TIME_B].getValue()), sr);
		float beta = 0.05f + params[BRIGHT_B].getValue() * 0.6f;
		lpB += beta * (outB - lpB);
		dB.write(feedB + ledFb(lpB * params[SUST_B].getValue() * 0.95f));

		float pan = params[ABPAN].getValue();
		float wetA = outA * MAKEUP, wetB = outB * MAKEUP;
		float wetMix = wetA * (1.f - pan) + wetB * pan;
		float dw = params[DWET].getValue();

		// Karl's routing: each channel stack's out jack is a fixed 40% dry /
		// 60% wet blend of its own channel. The mixer knob ("dry wet" silk)
		// touches only the mix jack: dry (A input) crossfaded against the wet
		// mix, and the A - B knob picks which channel's wet feeds that jack.
		outputs[A_OUTPUT].setVoltage(0.4f * dryA + 0.6f * wetA);
		outputs[B_OUTPUT].setVoltage(0.4f * dryB + 0.6f * wetB);
		outputs[MIX_OUTPUT].setVoltage(dryA * (1.f - dw) + wetMix * dw);

		// Audio-presence LEDs (Karl): only real audio lights them. A dead
		// zone keeps idle residual / DC from holding them on; ~10 ms attack,
		// ~0.35 s release so they go dark when the sound stops.
		auto ledTarget = [](float a, float b) {
			float s = std::max(std::fabs(a), std::fabs(b));
			return s < 0.15f ? 0.f : std::min(1.f, 0.35f + s * 0.15f);
		};
		float dt = args.sampleTime;
		float kUp = 1.f - std::expf(-dt / 0.01f), kDn = 1.f - std::expf(-dt / 0.35f);
		float tA = ledTarget(srcA, wetA), tB = ledTarget(srcB, wetB);
		ledSmA += (tA - ledSmA) * (tA > ledSmA ? kUp : kDn);
		ledSmB += (tB - ledSmB) * (tB > ledSmB ? kUp : kDn);
		lights[LED_A].setBrightness(ledSmA);
		lights[LED_B].setBrightness(ledSmB);
	}
};

struct DualDelayWidget : ModuleWidget {
	DualDelayWidget(DualDelay* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/dualdelay.svg")));

		// knob grid per the hardware photo (IMG_4849): left = A col 9.2,
		// middle = B col 33.1, rows 17 / 42.5 / 67.5; right column 50.2 carries
		// the two crossfaders at 30 / 54.5
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(9.2f, 17.f)), module, DualDelay::TIME_A));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(33.1f, 17.f)), module, DualDelay::TIME_B));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(50.2f, 30.f)), module, DualDelay::DWET));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(9.2f, 42.5f)), module, DualDelay::BRIGHT_A));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(33.1f, 42.5f)), module, DualDelay::BRIGHT_B));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(50.2f, 54.5f)), module, DualDelay::ABPAN));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(9.2f, 67.5f)), module, DualDelay::SUST_A));
		addParam(createParamCentered<MetalKnob>(mm2px(Vec(33.1f, 67.5f)), module, DualDelay::SUST_B));

		addChild(createLightCentered<MediumLight<YellowLight>>(mm2px(Vec(11.3f, 55.3f)), module, DualDelay::LED_A));
		addChild(createLightCentered<MediumLight<YellowLight>>(mm2px(Vec(33.4f, 55.2f)), module, DualDelay::LED_B));

		// jack zone per the hardware photo: in row 1 at 88.7 (in / sep-mux bat
		// in the middle / in-B), out row 109.4 below, mix at 49.6/99.8 under
		// the right column (dry wet / A-B knobs)
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(11.2f, 88.7f)), module, DualDelay::IN_INPUT));
		LeverSwitch* sep = createParamCentered<LeverSwitch>(mm2px(Vec(22.5f, 88.8f)), module, DualDelay::SEP_SWITCH);
		addParam(sep);
		sep->positions = 2;
		sep->flip = true; // sep up / mux down, like the panel labels
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(33.4f, 88.7f)), module, DualDelay::INB_INPUT));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(11.2f, 109.4f)), module, DualDelay::A_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(33.4f, 109.4f)), module, DualDelay::B_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(49.6f, 99.8f)), module, DualDelay::MIX_OUTPUT));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(21.18f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

	}
};

Model* modelDualDelay = createModel<DualDelay, DualDelayWidget>("dual-delay");