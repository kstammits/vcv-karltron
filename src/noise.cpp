// karltron Noise - white-noise generator (karltron.com/noise).
// The hardware core is single-transistor breakdown noise, amplified and
// split: red and blue are its 159 Hz one-pole taps (lowpass for red, the
// complement for blue), re-amplified to match white's level. The color
// knob crossfades red and blue into the Color out. The second knob
// thresholds noise into a random gate on a log-density scale: 0 = off
// (threshold above the source's peak), 1 = the densest; an amber LED
// pulses with it. Trig is a plain comparator level (high while the
// source is above the threshold). The source is the two-sample
// (triangular) noise lightly smoothed by a 100 Hz one-pole - white-noise
// grain, softer at the bottom - closer to the analog module's normal-
// distribution noise.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include <random>

// trig threshold table: 2*Phi^-1(1-d) at 65 equal knob stops, where
// d = 1e-6 * 750000^p is the log-density map (0.0001% .. 75%). Exact
// normal-inverse-CDF values; regenerate with:
//   [2*norm.ppf(1-1e-6*(0.75/1e-6)**(i/64)) for i in range(65)]
static const float TRIG_THR[65] = {
	9.5068f, 9.4211f, 9.3345f, 9.2473f, 9.1592f,
	9.0704f, 8.9808f, 8.8903f, 8.7990f, 8.7068f,
	8.6137f, 8.5197f, 8.4248f, 8.3288f, 8.2318f,
	8.1338f, 8.0347f, 7.9345f, 7.8331f, 7.7305f,
	7.6267f, 7.5217f, 7.4153f, 7.3075f, 7.1983f,
	7.0876f, 6.9753f, 6.8615f, 6.7459f, 6.6286f,
	6.5095f, 6.3885f, 6.2654f, 6.1402f, 6.0129f,
	5.8831f, 5.7510f, 5.6162f, 5.4786f, 5.3382f,
	5.1946f, 5.0477f, 4.8973f, 4.7431f, 4.5847f,
	4.4220f, 4.2545f, 4.0818f, 3.9034f, 3.7188f,
	3.5273f, 3.3281f, 3.1204f, 2.9029f, 2.6743f,
	2.4328f, 2.1764f, 1.9021f, 1.6059f, 1.2826f,
	0.9242f, 0.5181f, 0.0429f, -0.5436f, -1.3490f
};

struct Noise : Module {
	enum ParamId {
		COLOR_PARAM,
		TRIG_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		INPUTS_LEN
	};
	enum OutputId {
		OUT_WHITE_OUTPUT,
		OUT_RED_OUTPUT,
		OUT_BLUE_OUTPUT,
		OUT_COLOR_OUTPUT,
		OUT_TRIG_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LED_TRIG,
		LIGHTS_LEN
	};

	std::mt19937 rng{std::random_device{}()};
	std::uniform_real_distribution<float> ud{-1.f, 1.f};
	float lp = 0.f; // 159 Hz one-pole state (the red tap)
	float tga = 0.f; // 100 Hz one-pole state (the trig source)

	Noise() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(COLOR_PARAM, 0.f, 1.f, 0.5f, "Color (crossfades red and blue)");
		configParam(TRIG_PARAM, 0.f, 1.f, 0.f, "Trig density (log scale; 0 = off, 1 = densest gate)");
		configOutput(OUT_WHITE_OUTPUT, "White noise out");
		configOutput(OUT_RED_OUTPUT, "Red noise out (159 Hz lowpass)");
		configOutput(OUT_BLUE_OUTPUT, "Blue noise out (159 Hz highpass)");
		configOutput(OUT_COLOR_OUTPUT, "Color out (red/blue mix)");
		configOutput(OUT_TRIG_OUTPUT, "Trig out (walk above threshold)");
	}

	void process(const ProcessArgs& args) override {
		float white = ud(rng) * 5.f;
		// hardware's 159 Hz single pole; gain 8 re-amps the tap so the
		// rumble sits at a comparable level to white, like the board does
		const float lpA = 1.f - std::exp(-2.f * 3.14159265f * 159.f * args.sampleTime);
		lp += lpA * (white - lp);
		float red = std::min(std::max(lp * 8.f, -5.f), 5.f);
		float blue = white - lp;
		float c = params[COLOR_PARAM].getValue();
		outputs[OUT_WHITE_OUTPUT].setVoltage(white);
		outputs[OUT_RED_OUTPUT].setVoltage(red);
		outputs[OUT_BLUE_OUTPUT].setVoltage(blue);
		outputs[OUT_COLOR_OUTPUT].setVoltage((1.f - c) * red + c * blue);
		// trigger knob = log density over the full turn. The source is the
		// two-sample (triangular) noise lightly smoothed by a 100 Hz one-pole:
		// enough to soften the hash, high enough to keep the white noise
		// sound Karl wants (a 3 Hz walk lost it). Re-amped to sigma 2 V like
		// the red tap's gain-up; no clamp - clamping would pile density at
		// the rails and ruin the smooth bottom. Threshold is the normal
		// inverse CDF (TRIG_THR table, lerped between the 65 stops); at p=0
		// it sits at 9.51 V, above the source's peak, so the gate is off
		// (~1 rare blip per 5 min), climbing to the densest gate (75% high,
		// never constant) at full CW.
		const float tw = (ud(rng) + ud(rng)) * 2.5f;
		const float tgA = 1.f - std::exp(-2.f * 3.14159265f * 100.f * args.sampleTime);
		tga += tgA * (tw - tga);
		const float G = 2.f / (2.0412f * std::sqrt(tgA / (2.f - tgA)));
		const float tp = params[TRIG_PARAM].getValue() * 64.f;
		int ti = (int)tp;
		if (ti > 63) ti = 63;
		const float thr = TRIG_THR[ti] + (TRIG_THR[ti + 1] - TRIG_THR[ti]) * (tp - (float)ti);
		float g = tga * G > thr ? 10.f : 0.f;
		outputs[OUT_TRIG_OUTPUT].setVoltage(g);
		lights[LED_TRIG].setSmoothBrightness(g > 5.f ? 1.f : 0.f, args.sampleTime);
	}
};

struct NoiseWidget : ModuleWidget {
	NoiseWidget(Noise* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/noise.svg")));

		// one column per the hardware panel: color knob (yellow cap in the
		// photo, the house KarlKnob default), then the 0/+ trigger knob
		addParam(createParamCentered<KarlKnob>(mm2px(Vec(10.16f, 20.f)), module, Noise::COLOR_PARAM));
		KarlKnob* tk = createParamCentered<KarlKnob>(mm2px(Vec(10.16f, 40.f)), module, Noise::TRIG_PARAM);
		addParam(tk);
		tk->setCol(KCOL_GREEN);

		// five outputs in one column, names rotated beside them on the panel
		const float ys[5] = {58.f, 71.f, 84.f, 97.f, 110.f};
		for (int k = 0; k < 5; k++) {
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.16f, ys[k])), module, Noise::OUT_WHITE_OUTPUT + k));
		}
		// amber LED pulses with the trig, left of the Trig jack per photo
		addChild(createLightCentered<MediumLight<YellowLight>>(mm2px(Vec(5.44f, 110.f)), module, Noise::LED_TRIG));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(0.86f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
	}
};

Model* modelNoise = createModel<Noise, NoiseWidget>("noise");