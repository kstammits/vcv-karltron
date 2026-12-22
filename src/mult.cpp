// karltron mult — passive mult: 3 sets of 4 jacks, normalization switch chains sets
// Rack jacks are one-directional, so each set = 1 input + 3 outputs; the two
// NORM switches reproduce the hardware jumper that ties adjacent sets together.
#include "plugin.hpp"
#include "snail.hpp"

struct Mult : Module {
	enum ParamId {
		NORM1_PARAM,
		NORM2_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		IN0_INPUT,
		IN1_INPUT,
		IN2_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		OUT0_OUTPUT,
		OUT1_OUTPUT,
		OUT2_OUTPUT,
		OUT3_OUTPUT,
		OUT4_OUTPUT,
		OUT5_OUTPUT,
		OUT6_OUTPUT,
		OUT7_OUTPUT,
		OUT8_OUTPUT,
		OUTPUTS_LEN
	};
	enum LightId {
		LIGHTS_LEN
	};

	Mult() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(NORM1_PARAM, 0.f, 1.f, 0.f, "Norm: link set 1 to set 2");
		configParam(NORM2_PARAM, 0.f, 1.f, 0.f, "Norm: link set 2 to set 3");
		configInput(IN0_INPUT, "Set 1 in");
		configInput(IN1_INPUT, "Set 2 in");
		configInput(IN2_INPUT, "Set 3 in");
		for (int i = 0; i < OUTPUTS_LEN; i++) {
			configOutput(OUT0_OUTPUT + i, "Set " + std::to_string(i / 3 + 1) + " out");
		}
	}

	void process(const ProcessArgs& args) override {
		float v[3] = {0.f, 0.f, 0.f};
		int nch[3] = {1, 1, 1};
		int inIdx[3] = {IN0_INPUT, IN1_INPUT, IN2_INPUT};
		for (int s = 0; s < 3; s++) {
			if (inputs[inIdx[s]].isConnected()) {
				v[s] = inputs[inIdx[s]].getVoltage();
				nch[s] = inputs[inIdx[s]].getChannels();
			}
			else if (s > 0 && params[NORM1_PARAM + s - 1].getValue() > 0.5f) {
				// normalization: unconnected set follows the previous set, like the jumper
				v[s] = v[s - 1];
				nch[s] = nch[s - 1];
			}
		}
		for (int s = 0; s < 3; s++) {
			for (int k = 0; k < 3; k++) {
				Output* out = &outputs[OUT0_OUTPUT + s * 3 + k];
				if (out->isConnected()) {
					out->setChannels(nch[s]);
					out->setVoltage(v[s]);
				}
			}
		}
	}
};

struct MultWidget : ModuleWidget {
	MultWidget(Mult* module) : ModuleWidget(module) {
		setPanel(createPanel(asset::plugin(pluginInstance, "res/mult.svg")));

		// jack layout: 3 sets of 2x2, cols at x=6.4 / x=13.92, rows y=22..92
		float xs[2] = {6.4f, 13.92f};
		float ys[6] = {22.f, 36.f, 50.f, 64.f, 78.f, 92.f};
		int inIdx[3] = {Mult::IN0_INPUT, Mult::IN1_INPUT, Mult::IN2_INPUT};
		for (int s = 0; s < 3; s++) {
			// input = top-left jack of the set
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(xs[0], ys[s * 2])), module, inIdx[s]));
			// three outputs fill the rest of the set
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(xs[1], ys[s * 2])), module, Mult::OUT0_OUTPUT + s * 3 + 0));
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(xs[0], ys[s * 2 + 1])), module, Mult::OUT0_OUTPUT + s * 3 + 1));
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(xs[1], ys[s * 2 + 1])), module, Mult::OUT0_OUTPUT + s * 3 + 2));
		}

		// normalization switches on the divider lines
		addParam(createParam<Switch>(mm2px(Vec(10.16f, 43.f)), module, Mult::NORM1_PARAM));
		addParam(createParam<Switch>(mm2px(Vec(10.16f, 71.f)), module, Mult::NORM2_PARAM));

		// snail brand mark as texture (Rack's SVG renderer ignores <image>)
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(3.46f, 103.1f));
		sn->box.size = mm2px(Vec(13.4f, 7.37f));
		addChild(sn);
	}
};

Model* modelMult = createModel<Mult, MultWidget>("mult");