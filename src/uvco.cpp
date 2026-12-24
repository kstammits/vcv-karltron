// karltron uVCO — saw-core VCO/LFO with tri + sine converters and PW square
// Hardware (karltron.com/uvco): 8HP; saw core, triangle converter, sine converter,
// square with pulse-width knob + CV; hard sync resets all waveforms to minimum;
// coarse 0.1 Hz..>15 kHz. The brass dot left of PW is the board's cal trimpot
// (RV4, hole at 13.7/69.5 from the board): digital repro scales the octave range 0.9-1.1x,
// default 1.0. (The old level LED sat on that hole; the board has no LED.)
// Rack mapping: outputs +/-5 V; FM knob = amount applied to the fm jack.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include <cmath>

struct UVCO : Module {
	enum ParamId {
		COARSE_PARAM,
		FINE_PARAM,
		FM_PARAM,
		PW_PARAM,
		TRIM_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		VO_INPUT,
		FM_INPUT,
		SYNC_INPUT,
		PWM_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		SAW_OUTPUT,
		TRI_OUTPUT,
		SINE_OUTPUT,
		SQUARE_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	// sine lookup table
	float sineTable[256];

	double phase = 0.0;
	bool syncPrev = false;

	UVCO() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(COARSE_PARAM, 0.f, 1.f, 0.5f, "Coarse tune (0.1 Hz .. >15 kHz, up = 440 Hz)");
		configParam(FINE_PARAM, -1.f, 1.f, 0.f, "Fine tune (+/- 1 octave)");
		configParam(FM_PARAM, 0.f, 1.f, 0.4f, "FM amount for fm input");
		configParam(PW_PARAM, 0.f, 1.f, 0.6f, "Pulse width");
		configParam<TrimQuantity>(TRIM_PARAM, 0.9f, 1.1f, 1.0f, "V/oct cal trim (scales the whole octave range)");
		configInput(VO_INPUT, "1 V/oct");
		configInput(FM_INPUT, "FM CV (amount by FM knob)");
		configInput(SYNC_INPUT, "Sync (rising edge resets all waveforms)");
		configInput(PWM_INPUT, "Pulse width CV");
		configOutput(SAW_OUTPUT, "Saw");
		configOutput(TRI_OUTPUT, "Triangle");
		configOutput(SINE_OUTPUT, "Sine");
		configOutput(SQUARE_OUTPUT, "Square (PW)");

		for (int i = 0; i < 256; i++) {
			sineTable[i] = std::sin(2.0 * M_PI * i / 256.0);
		}
	}

	void process(const ProcessArgs& args) override {
		double dt = args.sampleTime;

		// hard sync: rising edge resets phase (all waveforms hit their minimum)
		bool syncNow = inputs[SYNC_INPUT].getVoltage() > 1.0f;
		if (syncNow && !syncPrev) {
			phase = 0.0;
		}
		syncPrev = syncNow;

		// pitch: coarse sets the range, fine/fm/v-o shift in octaves
		float voV = inputs[VO_INPUT].getVoltage();
		float fmOct = (inputs[FM_INPUT].getVoltage() / 5.0f) * params[FM_PARAM].getValue();
		// coarse law per hardware: fully CCW = 0.1 Hz (sub-audio), straight up = 440 Hz,
		// fully CW = >15 kHz; piecewise-linear in octaves around the up position
		float cp = params[COARSE_PARAM].getValue();
		float k = (cp <= 0.5f) ? cp * 24.212f : 12.106f + (cp - 0.5f) * 10.368f;
		// cal trim (Karl): scales the whole octave sum, not just v/oct
		float oct = params[TRIM_PARAM].getValue() *
			(k + params[FINE_PARAM].getValue() + fmOct + voV);
		double freq = 0.1 * std::pow(2.0, oct);

		// pulse width: knob + CV, clamped 1%..99%
		float duty = 0.01f + 0.98f * params[PW_PARAM].getValue() + inputs[PWM_INPUT].getVoltage() * 0.08f;
		duty = std::max(0.01f, std::min(0.99f, duty));

		phase += freq * dt;
		if (phase >= 1.0) {
			phase -= std::floor(phase);
		}

		float p = (float)phase;
		float saw = p * 10.0f - 5.0f;
		float tri = (4.0f * std::fabs(p - 0.5f) - 1.0f) * 5.0f;
		int idx = (int)(p * 256.0f) & 255;
		float sine = sineTable[idx] * 5.0f;
		float square = (p < duty) ? 5.0f : -5.0f;

		outputs[SAW_OUTPUT].setVoltage(saw);
		outputs[TRI_OUTPUT].setVoltage(tri);
		outputs[SINE_OUTPUT].setVoltage(sine);
		outputs[SQUARE_OUTPUT].setVoltage(square);
	}
};

struct UVCOWidget : ModuleWidget {
	UVCOWidget(UVCO* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/uvco.svg")));

		// Karl-style knobs: green / yellow / white / blue, per his panel photos
		KarlKnob* coarse = createParamCentered<KarlKnob>(mm2px(Vec(13.f, 20.f)), module, UVCO::COARSE_PARAM);
		addParam(coarse);
		coarse->setCol(KCOL_GREEN);
		KarlKnob* fine = createParamCentered<KarlKnob>(mm2px(Vec(28.5f, 34.f)), module, UVCO::FINE_PARAM);
		addParam(fine);
		fine->setCol(KCOL_YELLOW);
		KarlKnob* fm = createParamCentered<KarlKnob>(mm2px(Vec(12.5f, 50.f)), module, UVCO::FM_PARAM);
		addParam(fm);
		fm->setCol(KCOL_WHITE);
		KarlKnob* pw = createParamCentered<KarlKnob>(mm2px(Vec(28.f, 65.f)), module, UVCO::PW_PARAM);
		addParam(pw);
		pw->setCol(KCOL_BLUE);

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(8.5f, 83.f)), module, UVCO::VO_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.32f, 83.f)), module, UVCO::FM_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(32.14f, 83.f)), module, UVCO::SYNC_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(13.f, 96.f)), module, UVCO::PWM_INPUT));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(27.f, 96.f)), module, UVCO::SQUARE_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(8.5f, 108.f)), module, UVCO::SAW_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.32f, 108.f)), module, UVCO::TRI_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(32.14f, 108.f)), module, UVCO::SINE_OUTPUT));

		// gold cal trimpot at the board's RV4 hole, left of PW (same widget
		// and cal mapping as Saws: drag/wheel scales v/oct, dbl-click resets)
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(13.7f, 69.5f)), module, UVCO::TRIM_PARAM));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(11.02f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
	}
};

Model* modelUvco = createModel<UVCO, UVCOWidget>("uvco");