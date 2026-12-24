// karltron Perk — percussion voice, 8HP (karltron.com/perk)
// Hardware: any input waveform -> resonant filter -> VCA completes the
// voice. The envelope (CV over decay) feeds the filter through the Depth
// attenuator; internal noise source; the level jack is a BYO envelope that
// can be held open for a direct filter + overdrive; SSI2164 three VCAs for
// the resonant filter, fourth for volume; round 5mm red LED tracks the
// envelope (Karl): brightness = env/5, so it fires on trigger and decays
// with the envelope, not a fixed flash.
// Panel per the hardware photo (perk_pix_face.jpg).
// Digital render: trigger charges the envelope, envelope decays exponential
// (decay knob + CV); cutoff = base exp + freq CV + env*depth; resonant
// 2-pole SVF; the level jack is a BYO envelope that REPLACES the internal
// one for the whole voice when patched (depth + VCA + LED), exponential
// law (6 dB/V).
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include <cmath>
#include <random>
#include <algorithm>

struct Perk : Module {
	enum ParamId { CUTOFF_PARAM, DECAY_PARAM, DEPTH_PARAM, RESO_PARAM, PARAMS_LEN };
	enum InputId { TRIG_INPUT, IN_INPUT, LEVEL_INPUT, FREQ_INPUT, DECV_INPUT, INPUTS_LEN };
	enum OutputId { ENV_OUTPUT, NOISE_OUTPUT, OUT_OUTPUT, OUTPUTS_LEN };
	enum LightId { LED, LIGHTS_LEN };

	float env = 0.f, bp = 0.f, lp = 0.f;
	bool trigPrev = false;
	std::mt19937 rng{std::random_device{}()};
	std::uniform_real_distribution<float> ud{-1.f, 1.f};

	Perk() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(CUTOFF_PARAM, 0.f, 1.f, 0.6f, "Filter cutoff (exponential)");
		configParam(DECAY_PARAM, 0.f, 1.f, 0.5f, "Decay time (5 ms -> 3 s, CV scales it)");
		configParam(DEPTH_PARAM, 0.f, 1.f, 0.5f, "Depth (envelope into the cutoff)");
		configParam(RESO_PARAM, 0.f, 1.f, 0.2f, "Resonance (self-oscillates at the top)");
		configInput(TRIG_INPUT, "Trigger (rising edge fires the envelope)");
		configInput(IN_INPUT, "Input waveform");
		configInput(LEVEL_INPUT, "Level (BYO envelope; replaces the internal one when patched)");
		configInput(FREQ_INPUT, "Frequency CV over the cutoff");
		configInput(DECV_INPUT, "Decay CV over the envelope length");
		configOutput(ENV_OUTPUT, "Envelope");
		configOutput(NOISE_OUTPUT, "Noise");
		configOutput(OUT_OUTPUT, "Out (filtered voice)");
		configLight(LED);
	}

	// 60 Hz CCW -> 3.84 kHz CW
	static float fcHz(float p) {
		return 60.f * std::pow(64.f, p);
	}

	void process(const ProcessArgs& args) override {
		float sr = args.sampleRate;
		float dt = args.sampleTime;

		bool trig = inputs[TRIG_INPUT].getVoltage() > 1.f;
		if (trig && !trigPrev) {
			env = 5.f;
		}
		trigPrev = trig;

		float tau = 0.005f * std::pow(600.f, params[DECAY_PARAM].getValue());
		tau *= std::pow(2.f, std::min(std::max(inputs[DECV_INPUT].getVoltage(), -4.f), 4.f) * 0.33f);
		env *= std::expf(-dt / std::max(tau, 1e-4f));

		// the level jack is a BYO envelope: patched in it REPLACES the
		// internal envelope for the whole voice (depth + VCA + LED), never
		// adds to it - a held level opens the sound and stays open (Karl:
		// max(env, level) kept re-triggering the internal EG over it).
		// Scaled x1.5 (Karl: x2 was too hot): full open at 3.33 V, a held
		// 5 V still runs into overdrive like the hardware.
		bool byo = inputs[LEVEL_INPUT].isConnected();
		float lvl = std::min(std::max(inputs[LEVEL_INPUT].getVoltage() * 1.5f, 0.f), 10.f);
		float envUse = byo ? lvl : env;

		float noise = ud(rng) * 3.f;

		float fc = fcHz(params[CUTOFF_PARAM].getValue())
			* std::pow(2.f, std::min(std::max(inputs[FREQ_INPUT].getVoltage(), -5.f), 5.f) * 0.25f)
			* std::pow(2.f, (envUse / 5.f) * params[DEPTH_PARAM].getValue() * 2.f);
		fc = std::min(std::max(fc, 10.f), sr * 0.45f);
		float g = std::tan(M_PI * fc / sr);
		// q is the SVF damping (Q = 1/q), so the knob must LOWER it. The old
		// mapping raised it with the knob - resonance went backwards (Karl:
		// low clean, high muddled). Now q falls with the knob: Q ~ 0.7 at
		// zero (clean, near-Butterworth). Cubic term so the top end keeps
		// falling past Q~20: full = Q ~ 40, real self-oscillation (Karl).
		float reso = params[RESO_PARAM].getValue();
		float q = 1.5f / (1.f + reso * reso * reso * 60.f);

		float src = inputs[IN_INPUT].getVoltage() + noise * 0.25f;
		float hp = src - lp - q * bp;
		bp += g * hp;
		lp += g * bp;
		bp = std::min(std::max(bp, -10.f), 10.f);
		lp = std::min(std::max(lp, -10.f), 10.f);

		// VCA ctrl: the voice's envelope (internal, or the BYO level jack).
		// Exponential law (Karl): 6 dB/V, 0 dB at 5 V; the 1/32 floor is
		// subtracted so a closed VCA is silent instead of leaking ~3%.
		float ctrl = envUse;
		float vca = std::max(0.f, std::pow(2.f, ctrl - 5.f) - 0.03125f) * 1.032258f;

		outputs[ENV_OUTPUT].setVoltage(env);
		outputs[NOISE_OUTPUT].setVoltage(noise);
		outputs[OUT_OUTPUT].setVoltage(std::min(std::max(std::tanh(lp * 0.8f) * 5.f * vca, -6.f), 6.f));

		lights[LED].setBrightness(std::min(envUse / 5.f, 1.f));
	}
};

struct PerkWidget : ModuleWidget {
	PerkWidget(Perk* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/perk.svg")));

		// positions measured from mg_perk.jpg; KarlKnob colors per the
		// photo markers: green cutoff, orange decay, blue depth, pink res
		KarlKnob* cutoff = createParamCentered<KarlKnob>(mm2px(Vec(14.3f, 19.6f)), module, Perk::CUTOFF_PARAM);
		addParam(cutoff);
		cutoff->setCol(KCOL_GREEN);
		KarlKnob* decay = createParamCentered<KarlKnob>(mm2px(Vec(28.6f, 32.4f)), module, Perk::DECAY_PARAM);
		addParam(decay);
		decay->setCol(KCOL_ORANGE);
		KarlKnob* depth = createParamCentered<KarlKnob>(mm2px(Vec(12.9f, 49.1f)), module, Perk::DEPTH_PARAM);
		addParam(depth);
		depth->setCol(KCOL_BLUE);
		KarlKnob* reso = createParamCentered<KarlKnob>(mm2px(Vec(28.3f, 63.9f)), module, Perk::RESO_PARAM);
		addParam(reso);
		reso->setCol(KCOL_PINK);

		// 5mm round red dome per hardware photo (LargeLight is the 5mm LED svg)
		addChild(createLightCentered<LargeLight<RedLight>>(mm2px(Vec(29.f, 16.3f)), module, Perk::LED));

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(8.5f, 85.9f)), module, Perk::TRIG_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.3f, 85.9f)), module, Perk::IN_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(31.9f, 85.9f)), module, Perk::LEVEL_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(14.4f, 98.6f)), module, Perk::FREQ_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(26.1f, 98.6f)), module, Perk::DECV_INPUT));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(8.3f, 111.f)), module, Perk::ENV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.f, 111.f)), module, Perk::NOISE_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(31.6f, 111.f)), module, Perk::OUT_OUTPUT));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(12.5f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

	}
};

Model* modelPerk = createModel<Perk, PerkWidget>("perk");