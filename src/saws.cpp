// karltron Saws — triple sawtooth VCO (Saws2). Panel geometry from
// Saws2s.kicad_pcb (6HP x 128.5 mm): knob shaft holes, switch slot and jack
// positions are the board's own; label sizes are the board silkscreen bumped
// slightly for the Rack display (title 5 mm, labels 2.25-2.5 mm there).
// Hardware (karltron.com/saws): three independent saw cores share one V/O and
// one FM jack; vertical slide switches add each saw into the mix, the "+"
// mark = engaged; three gold trimpots per core calibrated V/oct tracking on
// the analog board. Digital reproduction keeps them as a savvy-user cal:
// each trimpot scales its saw's V/oct input by 0.9-1.1x, defaulted to
// 0.95/1.00/1.05 so the trio keeps phasing wide (phat basslines); coarse
// tune sets the range and three fine pots (~1.1 oct each) detune the cores.
// Rack mapping: out = sum of engaged saws / 3, so one saw = +/-5 V and all
// three = the fat chorus; fine knobs +/-0.55 oct match the measured pots.
#include "plugin.hpp"
#include "knob.hpp"
#include "switches.hpp"
#include "snail.hpp"
#include <cmath>
#include <cstdlib>

// Coarse tune readout in Hz, not the raw 0-1 pot value: the hover tooltip and
// drag line use the engine's piecewise law (mid = 440 Hz, CCW = 0.1 Hz,
// CW > 15 kHz), formatted for humans and parsed back from the menu field.
struct TuneQuantity : engine::ParamQuantity {
	std::string getDisplayValueString() override {
		float cp = getValue();
		float oct = (cp <= 0.5f) ? cp * 24.212f : 12.106f + (cp - 0.5f) * 10.368f;
		float hz = 0.1f * std::pow(2.0f, oct);
		char buf[32];
		if (hz >= 1000.f) snprintf(buf, sizeof(buf), "%.1f kHz", hz / 1000.f);
		else if (hz >= 100.f) snprintf(buf, sizeof(buf), "%.0f Hz", hz);
		else if (hz >= 10.f) snprintf(buf, sizeof(buf), "%.1f Hz", hz);
		else snprintf(buf, sizeof(buf), "%.2f Hz", hz);
		return buf;
	}

	void setDisplayValueString(std::string s) override {
		float hz = std::strtof(s.c_str(), nullptr);
		if (hz <= 0.f) return;
		if (s.find("k") != std::string::npos) hz *= 1000.f;
		float oct = std::log2(hz / 0.1f);
		float cp = (oct <= 12.106f) ? oct / 24.212f : 0.5f + (oct - 12.106f) / 10.368f;
		setValue(std::max(0.f, std::min(1.f, cp)));
	}
};

struct Saws : Module {
	enum ParamId {
		TUNE_PARAM,
		FINE1_PARAM,
		FINE2_PARAM,
		FINE3_PARAM,
		FM_PARAM,
		TRIM1_PARAM,
		TRIM2_PARAM,
		TRIM3_PARAM,
		SAW1_SWITCH,
		SAW2_SWITCH,
		SAW3_SWITCH,
		PARAMS_LEN
	};
	enum InputId {
		VO_INPUT,
		FM_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		OUT_OUTPUT,
		OUTPUTS_LEN
	};

	// three free-running cores, staggered so all-on starts wide (chorus)
	double phase[3] = {0.0, 0.333, 0.667};

	Saws() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, 0);
		configParam<TuneQuantity>(TUNE_PARAM, 0.f, 1.f, 0.5f, "Coarse tune (0.1 Hz .. >15 kHz, up = 440 Hz)");
		configParam(FINE1_PARAM, -0.55f, 0.55f, 0.f, "Saw 1 fine tune (+/- half octave)");
		configParam(FINE2_PARAM, -0.55f, 0.55f, 0.f, "Saw 2 fine tune (+/- half octave)");
		configParam(FINE3_PARAM, -0.55f, 0.55f, 0.f, "Saw 3 fine tune (+/- half octave)");
		configParam(FM_PARAM, 0.f, 1.f, 0.f, "FM amount for fm input");
		configParam<TrimQuantity>(TRIM1_PARAM, 0.9f, 1.1f, 0.95f, "Saw 1 V/oct cal trim (scales the whole octave range)");
		configParam<TrimQuantity>(TRIM2_PARAM, 0.9f, 1.1f, 1.0f, "Saw 2 V/oct cal trim (scales the whole octave range)");
		configParam<TrimQuantity>(TRIM3_PARAM, 0.9f, 1.1f, 1.05f, "Saw 3 V/oct cal trim (scales the whole octave range)");
		configSwitch(SAW1_SWITCH, 0.f, 1.f, 1.f, "Saw 1 in the mix (+ engaged)");
		configSwitch(SAW2_SWITCH, 0.f, 1.f, 1.f, "Saw 2 in the mix (+ engaged)");
		configSwitch(SAW3_SWITCH, 0.f, 1.f, 1.f, "Saw 3 in the mix (+ engaged)");
		configInput(VO_INPUT, "1 V/oct");
		configInput(FM_INPUT, "FM CV (amount by FM knob)");
		configOutput(OUT_OUTPUT, "Saw mix");
	}

	void process(const ProcessArgs& args) override {
		double dt = args.sampleTime;
		// coarse law shared with uVCO: mid = 440 Hz at 0 V, sub-audio CCW,
		// >15 kHz CW; each core adds its fine pot, the FM jack and V/oct
		float cp = params[TUNE_PARAM].getValue();
		float k = (cp <= 0.5f) ? cp * 24.212f : 12.106f + (cp - 0.5f) * 10.368f;
		float voV = inputs[VO_INPUT].getVoltage();
		float fmOct = (inputs[FM_INPUT].getVoltage() / 5.0f) * params[FM_PARAM].getValue();
		const float fine[3] = {
			params[FINE1_PARAM].getValue(),
			params[FINE2_PARAM].getValue(),
			params[FINE3_PARAM].getValue()
		};
		// per-saw V/oct cal (the digital trimpots), default spread; each
		// trimpot scales its core's whole octave sum (Karl's wrap)
		const float trim[3] = {
			params[TRIM1_PARAM].getValue(),
			params[TRIM2_PARAM].getValue(),
			params[TRIM3_PARAM].getValue()
		};
		float mix = 0.0f;
		for (int i = 0; i < 3; i++) {
			double freq = 0.1 * std::pow(2.0, trim[i] * (k + fine[i] + fmOct + voV));
			phase[i] += freq * dt;
			if (phase[i] >= 1.0) {
				phase[i] -= std::floor(phase[i]);
			}
			if (params[SAW1_SWITCH + i].getValue() > 0.5f) {
				mix += (float)phase[i] * 10.0f - 5.0f;
			}
		}
		outputs[OUT_OUTPUT].setVoltage(mix / 3.0f);
	}
};

struct SawsWidget : ModuleWidget {
	SawsWidget(Saws* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/saws.svg")));

		// knob colors per the hardware photo, but wiring per Karl's correction:
		// the green knob is the coarse tune (the "Tune" silk sits beside it),
		// the top yellow is fine 1, fm red (KarlKnob wedge/pointer follow)
		KarlKnob* tune = createParamCentered<KarlKnob>(mm2px(Vec(20.54f, 17.1f)), module, Saws::FINE1_PARAM);
		addParam(tune);
		tune->setCol(KCOL_YELLOW);
		KarlKnob* f1 = createParamCentered<KarlKnob>(mm2px(Vec(9.94f, 33.4f)), module, Saws::TUNE_PARAM);
		addParam(f1);
		f1->setCol(KCOL_GREEN);
		KarlKnob* f2 = createParamCentered<KarlKnob>(mm2px(Vec(20.54f, 49.6f)), module, Saws::FINE2_PARAM);
		addParam(f2);
		f2->setCol(KCOL_YELLOW);
		KarlKnob* fm = createParamCentered<KarlKnob>(mm2px(Vec(9.94f, 65.9f)), module, Saws::FM_PARAM);
		addParam(fm);
		fm->setCol(KCOL_RED);
		KarlKnob* f3 = createParamCentered<KarlKnob>(mm2px(Vec(20.54f, 82.1f)), module, Saws::FINE3_PARAM);
		addParam(f3);
		f3->setCol(KCOL_YELLOW);

		// slide switches at the board's switch slots, right column (y from the
		// flat MG render: 32.7 / 64.9 / 97.2)
		addParam(createParamCentered<SlideSwitch>(mm2px(Vec(23.2f, 32.7f)), module, Saws::SAW1_SWITCH));
		addParam(createParamCentered<SlideSwitch>(mm2px(Vec(23.2f, 64.9f)), module, Saws::SAW2_SWITCH));
		addParam(createParamCentered<SlideSwitch>(mm2px(Vec(23.2f, 97.2f)), module, Saws::SAW3_SWITCH));

		// gold cal trimpots at the board's 2.5 mm trim holes, left of the
		// switches: drag up/down scales this saw's v/oct 0.9-1.1x
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(19.14f, 27.5f)), module, Saws::TRIM1_PARAM));
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(19.14f, 60.75f)), module, Saws::TRIM2_PARAM));
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(19.14f, 92.6f)), module, Saws::TRIM3_PARAM));

		// jacks per the flat MG render: fm left mid, v/o bottom left, out bottom right
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.0f, 96.f)), module, Saws::FM_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.0f, 110.7f)), module, Saws::VO_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(22.4f, 110.3f)), module, Saws::OUT_OUTPUT));

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(8.64f, 116.55f));
		sn->box.size = mm2px(Vec(21.6f, 11.9f));
		addChild(sn);
	}
};

Model* modelSaws = createModel<Saws, SawsWidget>("saws");