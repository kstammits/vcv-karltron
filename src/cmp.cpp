// karltron CMP - dual comparator (karltron.com/cmp).
// Per channel: A in, B in, green LED, C out. C = A > B, unipolar:
// 0 V low, 10 V high (the hardware LM358 on the +12 V rail clips at
// ~0-11 V; 10 V is the house max). B jacks normal to +12 V through the
// threshold knob, which attenuates the B path either way (Karl):
// unpatched it sets the threshold from the +12 V rail, patched it scales
// the patched signal.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"

struct Cmp : Module {
	enum ParamId {
		THR_A_PARAM,
		THR_B_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		IN_A_A_INPUT,
		IN_B_A_INPUT,
		IN_A_B_INPUT,
		IN_B_B_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		OUT_C_A_OUTPUT,
		OUT_C_B_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LED_A,
		LED_B,
		LIGHTS_LEN
	};

	Cmp() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(THR_A_PARAM, 0.f, 1.f, 0.5f, "A threshold (attenuates the B path (+12 V normed when unpatched))");
		configParam(THR_B_PARAM, 0.f, 1.f, 0.5f, "B threshold (attenuates the B path (+12 V normed when unpatched))");
		configInput(IN_A_A_INPUT, "A compare in");
		configInput(IN_B_A_INPUT, "B compare in (norm +12 V)");
		configInput(IN_A_B_INPUT, "A compare in");
		configInput(IN_B_B_INPUT, "B compare in (norm +12 V)");
		configOutput(OUT_C_A_OUTPUT, "C out (A > B)");
		configOutput(OUT_C_B_OUTPUT, "C out (A > B)");
	}

	void process(const ProcessArgs& args) override {
		const int aIn[2] = {IN_A_A_INPUT, IN_A_B_INPUT};
		const int bIn[2] = {IN_B_A_INPUT, IN_B_B_INPUT};
		for (int s = 0; s < 2; s++) {
			// the knob attenuates the B path either way: the normalled
			// +12 V rail when unpatched, the patched signal when patched
			float b = inputs[bIn[s]].isConnected() ? inputs[bIn[s]].getVoltage() : 12.f;
			b *= params[THR_A_PARAM + s].getValue();
			float out = inputs[aIn[s]].getVoltage() > b ? 10.f : 0.f;
			outputs[OUT_C_A_OUTPUT + s].setVoltage(out);
			lights[LED_A + s].setSmoothBrightness(out > 0.5f ? 1.f : 0.f, args.sampleTime);
		}
	}
};

struct CmpWidget : ModuleWidget {
	CmpWidget(Cmp* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/cmp.svg")));

		// green 16 mm KarlKnobs staggered diagonally per the hw photo
		// (hw_cmp_panel_grid): centers ~25mm apart, rims clear
		KarlKnob* ka = createParamCentered<KarlKnob>(mm2px(Vec(9.5f, 21.f)), module, Cmp::THR_A_PARAM);
		addParam(ka);
		ka->setCol(KCOL_GREEN);
		KarlKnob* kb = createParamCentered<KarlKnob>(mm2px(Vec(19.5f, 44.f)), module, Cmp::THR_B_PARAM);
		addParam(kb);
		kb->setCol(KCOL_GREEN);

		// two channels in aligned columns per the hardware print:
		// A jacks, B jacks, green LEDs, C jacks stacked tight at the bottom
		// (hw rows ~70/86/98/110); row symbols A > B = C centered
		const float xs[2] = {7.62f, 22.86f};
		const float ys[3] = {70.f, 86.f, 110.f}; // A, B, C rows; LED row at 98
		const int inA[2] = {Cmp::IN_A_A_INPUT, Cmp::IN_A_B_INPUT};
		const int inB[2] = {Cmp::IN_B_A_INPUT, Cmp::IN_B_B_INPUT};
		for (int s = 0; s < 2; s++) {
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(xs[s], ys[0])), module, inA[s]));
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(xs[s], ys[1])), module, inB[s]));
			// 5mm green domes like the Perk's (LargeLight = the 5mm LED svg)
			addChild(createLightCentered<LargeLight<GreenLight>>(mm2px(Vec(xs[s], 98.f)), module, Cmp::LED_A + s));
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(xs[s], ys[2])), module, Cmp::OUT_C_A_OUTPUT + s));
		}
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(9.6f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
	}
};

Model* modelCmp = createModel<Cmp, CmpWidget>("cmp");