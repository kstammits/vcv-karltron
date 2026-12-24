// karltron XORBell — two XOR logic circuits over five drone oscillators, 8HP
// (karltron.com/xorbell)
// Hardware: 4070 XOR + 40106 inverters. Five drone oscillators, deliberately
// offset by five v/oct trimmers ("keeping them offset allows for the
// dissonant metallic drone"). Karl: the key to the tone is that the five
// trimmers do NOT default to 1.0 - each osc gets its own scale - so every
// default here is off-nominal and unique. Under two output circuits. Green
// knobs = primary tune per side; white knobs = attenuverters for the cv jack
// per side; each circuit also works as a logic XOR for rhythm when driven.
// Panel per the hardware photo / module-view video.
// Digital render: five square drones (side A tune = 2 oscs, side B tune =
// 3) in a cascaded XOR tree with normals (Karl): in A normals to osc1^osc2,
// in A2 to osc3, out A is their parity and normals up to in B, in B2 to
// osc4^osc5, so out B is the five-osc parity - the cacophony. A plugged
// cable breaks its jack's normal; over 0.5 V counts as high.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include <cmath>
#include <algorithm>

struct Xorbell : Module {
	enum ParamId {
		TUNE_A, TUNE_B, ATTV_A, ATTV_B,
		TRIM1, TRIM2, TRIM3, TRIM4, TRIM5,
		PARAMS_LEN
	};
	enum InputId { IN_A, IN_A2, CV_A, IN_B, IN_B2, CV_B, INPUTS_LEN };
	enum OutputId { OUT_A, OUT_B, OUTPUTS_LEN };

	float ph[5] = {0.f, 0.f, 0.f, 0.f, 0.f};

	Xorbell() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN);
		configParam(TUNE_A, 0.f, 1.f, 0.5f, "Primary tune, side A (exponential drone base)");
		configParam(TUNE_B, 0.f, 1.f, 0.5f, "Primary tune, side B (exponential drone base)");
		// default +0.2 (Karl): 0 nulls the CV jacks entirely, no action
		configParam(ATTV_A, -1.f, 1.f, 0.2f, "CV attenuverter, side A (bipolar)");
		configParam(ATTV_B, -1.f, 1.f, 0.2f, "CV attenuverter, side B (bipolar)");
		configParam<TrimQuantity>(TRIM1, 0.9f, 1.1f, 0.95f, "Osc 1 v/oct cal trim (offset = dissonance)");
		configParam<TrimQuantity>(TRIM2, 0.9f, 1.1f, 0.98f, "Osc 2 v/oct cal trim (offset = dissonance)");
		configParam<TrimQuantity>(TRIM3, 0.9f, 1.1f, 1.05f, "Osc 3 v/oct cal trim (offset = dissonance)");
		configParam<TrimQuantity>(TRIM4, 0.9f, 1.1f, 0.97f, "Osc 4 v/oct cal trim (offset = dissonance)");
		configParam<TrimQuantity>(TRIM5, 0.9f, 1.1f, 1.03f, "Osc 5 v/oct cal trim (offset = dissonance)");
		configInput(IN_A, "In A (logic operand 1, side A; over 0.5 V is high)");
		configInput(IN_A2, "In A2 (logic operand 2, side A)");
		configInput(CV_A, "CV A (through the attenuverter)");
		configInput(IN_B, "In B (logic operand 1, side B; over 0.5 V is high)");
		configInput(IN_B2, "In B2 (logic operand 2, side B)");
		configInput(CV_B, "CV B (through the attenuverter)");
		configOutput(OUT_A, "Out A (side A drone / XOR)");
		configOutput(OUT_B, "Out B (side B drone / XOR)");
	}

	// 40 Hz CCW -> 1.28 kHz CW
	static float tuneHz(float p) {
		return 40.f * std::pow(32.f, p);
	}

	void process(const ProcessArgs& args) override {
		float sr = args.sampleRate;
		float cvA = std::min(std::max(inputs[CV_A].getVoltage(), -5.f), 5.f) * params[ATTV_A].getValue();
		float cvB = std::min(std::max(inputs[CV_B].getVoltage(), -5.f), 5.f) * params[ATTV_B].getValue();
		float fA = tuneHz(params[TUNE_A].getValue()) * std::pow(2.f, cvA);
		float fB = tuneHz(params[TUNE_B].getValue()) * std::pow(2.f, cvB);
		float f[5] = {fA, fA, fB, fB, fB};
		float trim[5] = {
			params[TRIM1].getValue(), params[TRIM2].getValue(), params[TRIM3].getValue(),
			params[TRIM4].getValue(), params[TRIM5].getValue()
		};

		float s[5];
		for (int i = 0; i < 5; i++) {
			ph[i] += f[i] * trim[i] / sr;
			ph[i] -= std::floor(ph[i]); // floor-wrap like uVCO/Saws: a
			                           // single -=1 leaks if f/sr >= 1
			s[i] = ph[i] < 0.5f ? 1.f : -1.f;
		}

		// cascaded XOR tree with normals (Karl): unpatched jacks carry the
		// osc chain - in A normals to osc1^osc2, in A2 to osc3, out A is
		// their parity and normals up to in B, in B2 to osc4^osc5, out B is
		// the five-osc parity. A plug breaks the normal on that jack.
		bool hiA  = inputs[IN_A].isConnected() ? inputs[IN_A].getVoltage() > 0.5f : s[0] != s[1];
		bool hiA2 = inputs[IN_A2].isConnected() ? inputs[IN_A2].getVoltage() > 0.5f : s[2] > 0.f;
		bool hiB2 = inputs[IN_B2].isConnected() ? inputs[IN_B2].getVoltage() > 0.5f : s[3] != s[4];
		float xa = (hiA != hiA2) ? 5.f : -5.f;
		outputs[OUT_A].setVoltage(xa);
		bool hiB = inputs[IN_B].isConnected() ? inputs[IN_B].getVoltage() > 0.5f : xa > 0.f;
		float xb = (hiB != hiB2) ? 5.f : -5.f;
		outputs[OUT_B].setVoltage(xb);
	}
};

struct XorbellWidget : ModuleWidget {
	XorbellWidget(Xorbell* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/xorbell.svg")));

		// positions measured from mg_xorbell.jpg; KarlKnob colors per the
		// photo markers: green tunes, white attenuverters
		KarlKnob* tuneA = createParamCentered<KarlKnob>(mm2px(Vec(12.5f, 17.f)), module, Xorbell::TUNE_A);
		addParam(tuneA);
		tuneA->setCol(KCOL_GREEN);
		KarlKnob* tuneB = createParamCentered<KarlKnob>(mm2px(Vec(28.2f, 31.6f)), module, Xorbell::TUNE_B);
		addParam(tuneB);
		tuneB->setCol(KCOL_GREEN);
		KarlKnob* attvA = createParamCentered<KarlKnob>(mm2px(Vec(13.f, 47.1f)), module, Xorbell::ATTV_A);
		addParam(attvA);
		attvA->setCol(KCOL_WHITE);
		KarlKnob* attvB = createParamCentered<KarlKnob>(mm2px(Vec(28.1f, 62.5f)), module, Xorbell::ATTV_B);
		addParam(attvB);
		attvB->setCol(KCOL_WHITE);
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(28.2f, 20.2f)), module, Xorbell::TRIM1));
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(12.8f, 30.3f)), module, Xorbell::TRIM2));
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(12.7f, 35.7f)), module, Xorbell::TRIM3));
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(12.8f, 60.9f)), module, Xorbell::TRIM4));
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(12.9f, 67.2f)), module, Xorbell::TRIM5));

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.4f, 86.2f)), module, Xorbell::IN_A));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.3f, 97.8f)), module, Xorbell::IN_A2));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.f, 91.7f)), module, Xorbell::CV_A));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(33.1f, 85.9f)), module, Xorbell::IN_B));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(32.9f, 97.6f)), module, Xorbell::IN_B2));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(19.7f, 103.3f)), module, Xorbell::CV_B));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(7.5f, 108.7f)), module, Xorbell::OUT_A));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(32.7f, 108.2f)), module, Xorbell::OUT_B));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(11.02f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// snail per the hardware panel photo: ink 20.0 x 11.3 at (11.0,
		// 116.5); snail.png ink is 90% x 88% of its box, hence 22.2 x 12.8
	}
};

Model* modelXorbell = createModel<Xorbell, XorbellWidget>("xorbell");