// karltron Mixer — DC-coupled 4-channel summing bus (karltron.com/mixer)
// Hardware: 6HP, one TL072, ~4mA/rail. Four input level knobs + one master;
// DC-coupled so audio and CV both sum (site: "level shifting is important").
// Panel per ModularGrid render: channel jacks left, small metal/dot knobs
// right; divider line; master knob (green KarlKnob) + out jack below; brass
// dots top-left/bottom-left; snail bottom.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"

struct Mixer : Module {
	enum ParamId {
		CH1_PARAM,
		CH2_PARAM,
		CH3_PARAM,
		CH4_PARAM,
		MASTER_PARAM,
		PARAMS_LEN
	};
	enum InputId { IN1_INPUT, IN2_INPUT, IN3_INPUT, IN4_INPUT, INPUTS_LEN };
	enum OutputId { OUT_OUTPUT, OUTPUTS_LEN };

	Mixer() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN);
		// channel knobs attenuate (0..1, unity = max); only the master boosts (0..2x)
		configParam(CH1_PARAM, 0.f, 1.f, 1.f, "Channel 1 level");
		configParam(CH2_PARAM, 0.f, 1.f, 1.f, "Channel 2 level");
		configParam(CH3_PARAM, 0.f, 1.f, 1.f, "Channel 3 level");
		configParam(CH4_PARAM, 0.f, 1.f, 1.f, "Channel 4 level");
		configParam(MASTER_PARAM, 0.f, 2.f, 1.f, "Master out (0 .. 2x)");
		configInput(IN1_INPUT, "In 1 (DC-coupled)");
		configInput(IN2_INPUT, "In 2 (DC-coupled)");
		configInput(IN3_INPUT, "In 3 (DC-coupled)");
		configInput(IN4_INPUT, "In 4 (DC-coupled)");
		configOutput(OUT_OUTPUT, "Out (sum)");
	}

	void process(const ProcessArgs& args) override {
		float s = 0.f;
		s += inputs[IN1_INPUT].getVoltage() * params[CH1_PARAM].getValue();
		s += inputs[IN2_INPUT].getVoltage() * params[CH2_PARAM].getValue();
		s += inputs[IN3_INPUT].getVoltage() * params[CH3_PARAM].getValue();
		s += inputs[IN4_INPUT].getVoltage() * params[CH4_PARAM].getValue();
		outputs[OUT_OUTPUT].setVoltage(s * params[MASTER_PARAM].getValue());
	}
};

struct MixerWidget : ModuleWidget {
	MixerWidget(Mixer* module) : ModuleWidget(module) {
		setPanel(createPanel(asset::plugin(pluginInstance, "res/mixer.svg")));

		const float jx = 7.5f, kx = 20.f;
		const float ys[4] = {22.f, 44.f, 66.f, 88.f};
		for (int i = 0; i < 4; i++) {
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(jx, ys[i])), module, Mixer::IN1_INPUT + i));
			addParam(createParamCentered<DotKnob>(mm2px(Vec(kx, ys[i])), module, Mixer::CH1_PARAM + i));
		}

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(jx, 112.f)), module, Mixer::OUT_OUTPUT));

		KarlKnob* m = createParamCentered<KarlKnob>(mm2px(Vec(kx, 111.f)), module, Mixer::MASTER_PARAM);
		addParam(m);
		m->setCol(0.30f, 0.78f, 0.35f); // green, as on the render

		// snail brand mark, bottom (texture widget; Rack SVG ignores <image>)
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(7.4f, 115.6f));
		sn->box.size = mm2px(Vec(22.4f, 12.3f));
		addChild(sn);
	}
};

Model* modelMixer = createModel<Mixer, MixerWidget>("mixer");