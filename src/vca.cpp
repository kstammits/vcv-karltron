// karltron VCA - basic dual voltage-controlled amplifier.
// Per side: one audio in, two CV ins that sum, one out; the blue knob is a
// level that works alone (default open), the summed CV rides on top of it
// (+/-1 around it, clamped 0..1); the slide switch picks the CV curve:
// up = linear, down = exponential (the square). Unity gain at full open,
// so a bare patch passes through until CV closes it.
#include "plugin.hpp"
#include "knob.hpp"
#include "switches.hpp"
#include "snail.hpp"
#include <algorithm>
#include <cmath>

struct Vca : Module {
	enum ParamId {
		LVL_A_PARAM,
		LVL_B_PARAM,
		CRV_A_PARAM,
		CRV_B_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		IN_A_INPUT,
		CV1_A_INPUT,
		CV2_A_INPUT,
		IN_B_INPUT,
		CV1_B_INPUT,
		CV2_B_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		OUT_A_OUTPUT,
		OUT_B_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	Vca() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(LVL_A_PARAM, 0.f, 1.f, 1.f, "A level (CV sums on top, 0 = closed)");
		configParam(LVL_B_PARAM, 0.f, 1.f, 1.f, "B level (CV sums on top, 0 = closed)");
		configSwitch(CRV_A_PARAM, 0.f, 1.f, 1.f, "A CV curve (up = logarithmic, down = linear)");
		configSwitch(CRV_B_PARAM, 0.f, 1.f, 1.f, "B CV curve (up = logarithmic, down = linear)");
		configInput(IN_A_INPUT, "A audio in");
		configInput(CV1_A_INPUT, "A cv 1 (summed with cv 2)");
		configInput(CV2_A_INPUT, "A cv 2 (summed with cv 1)");
		configInput(IN_B_INPUT, "B audio in");
		configInput(CV1_B_INPUT, "B cv 1 (summed with cv 2)");
		configInput(CV2_B_INPUT, "B cv 2 (summed with cv 1)");
		configOutput(OUT_A_OUTPUT, "A out");
		configOutput(OUT_B_OUTPUT, "B out");
	}

	void process(const ProcessArgs& args) override {
		const int inIdx[2] = {IN_A_INPUT, IN_B_INPUT};
		const int cvIdx[2][2] = {
			{CV1_A_INPUT, CV2_A_INPUT},
			{CV1_B_INPUT, CV2_B_INPUT}
		};
		for (int s = 0; s < 2; s++) {
			// the two CV ins sum; n is +/-1 of modulation around the knob
			float cv = inputs[cvIdx[s][0]].getVoltage() + inputs[cvIdx[s][1]].getVoltage();
			float n = std::min(std::max(cv / 10.f, -1.f), 1.f);
			float u = std::min(std::max(params[LVL_A_PARAM + s].getValue() + n, 0.f), 1.f);
			// hardware prints Log (up) / Lin (down): log = concave log-shaped
			// curve (fast opening at low CV), lin = straight
			float g = u;
			if (params[CRV_A_PARAM + s].getValue() > 0.5f) {
				g = std::log(1.f + 9.f * u) / std::log(10.f);
			}
			float out = std::min(std::max(inputs[inIdx[s]].getVoltage() * g, -10.f), 10.f);
			outputs[OUT_A_OUTPUT + s].setVoltage(out);
		}
	}
};

struct VcaWidget : ModuleWidget {
	VcaWidget(Vca* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/vca.svg")));

		// blue 16 mm KarlKnobs staggered diagonally per the hardware panel
		// (hw_vca.jpeg: centers 9.7/18 and 20.3/38); the curve toggles and
		// jack rows sit in aligned rows below them
		KarlKnob* ka = createParamCentered<KarlKnob>(mm2px(Vec(9.7f, 18.f)), module, Vca::LVL_A_PARAM);
		addParam(ka);
		ka->setCol(KCOL_BLUE);
		KarlKnob* kb = createParamCentered<KarlKnob>(mm2px(Vec(20.3f, 38.f)), module, Vca::LVL_B_PARAM);
		addParam(kb);
		kb->setCol(KCOL_BLUE);
		// curve toggles in one aligned row under the knobs, per hardware (62)
		addParam(createParamCentered<SlideSwitch>(mm2px(Vec(7.62f, 62.f)), module, Vca::CRV_A_PARAM));
		addParam(createParamCentered<SlideSwitch>(mm2px(Vec(22.86f, 62.f)), module, Vca::CRV_B_PARAM));

		// jacks: four aligned rows per side, top to bottom cv / cv / in / out;
		// row spacing ~11.5 mm per the hardware photo, not 16
		const float xs[2] = {7.62f, 22.86f};
		const float ys[4] = {76.2f, 87.6f, 99.4f, 110.6f};
		const int ins[2][3] = {
			{Vca::CV1_A_INPUT, Vca::CV2_A_INPUT, Vca::IN_A_INPUT},
			{Vca::CV1_B_INPUT, Vca::CV2_B_INPUT, Vca::IN_B_INPUT}
		};
		for (int s = 0; s < 2; s++) {
			for (int k = 0; k < 3; k++) {
				addInput(createInputCentered<PJ301MPort>(mm2px(Vec(xs[s], ys[k])), module, ins[s][k]));
			}
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(xs[s], ys[3])), module, Vca::OUT_A_OUTPUT + s));
		}
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(9.6f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
	}
};

Model* modelVca = createModel<Vca, VcaWidget>("vca");