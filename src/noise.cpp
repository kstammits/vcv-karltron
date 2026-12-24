// karltron Noise - white-noise generator (karltron.com/noise).
// The hardware core is single-transistor breakdown noise, amplified and
// split: red and blue are its 159 Hz one-pole taps (lowpass for red, the
// complement for blue), re-amplified to match white's level. The color
// knob crossfades red and blue into the Color out. The second knob
// thresholds the white noise into a random gate: 0 = no triggers, 1 =
// constant; an amber LED pulses with it. Trig is a plain comparator level
// (high while white is above the threshold).
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include <random>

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

	Noise() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(COLOR_PARAM, 0.f, 1.f, 0.5f, "Color (crossfades red and blue)");
		configParam(TRIG_PARAM, 0.f, 1.f, 0.f, "Trig threshold (0 = no triggers, 1 = constant)");
		configOutput(OUT_WHITE_OUTPUT, "White noise out");
		configOutput(OUT_RED_OUTPUT, "Red noise out (159 Hz lowpass)");
		configOutput(OUT_BLUE_OUTPUT, "Blue noise out (159 Hz highpass)");
		configOutput(OUT_COLOR_OUTPUT, "Color out (red/blue mix)");
		configOutput(OUT_TRIG_OUTPUT, "Trig out (white above threshold)");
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
		// threshold knob maps the gate density: 0 never crosses, 1 always
		float thr = 5.f - 10.f * params[TRIG_PARAM].getValue();
		float g = white > thr ? 10.f : 0.f;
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
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.62f, ys[k])), module, Noise::OUT_WHITE_OUTPUT + k));
		}
		// amber LED pulses with the trig, left of the Trig jack per photo
		addChild(createLightCentered<MediumLight<YellowLight>>(mm2px(Vec(2.9f, 110.f)), module, Noise::LED_TRIG));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(0.86f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
	}
};

Model* modelNoise = createModel<Noise, NoiseWidget>("noise");