// karltron Crimps — logic / invert / rectify / min-max / noise / S&H utility,
// 4HP (karltron.com/crimps)
// Hardware: from-scratch rewrite of Mutable Instruments Kinks (cc-by-sa,
// Karl's boards), identical featureset sans LEDs. Behavior per the Kinks
// reference (Audible Instruments VCV): sign input -> invert / half-rectify /
// full-rectify; logic A+B -> max / min (and/or for logic signals); Gaussian
// noise source; sample & hold with its own trigger (unpatched S&H input
// normalizes to the noise).
// Panel per mgm_crimps render: light panel, SIGN / LOGIC / S&H sections,
// two jack columns, glyphs for the waveforms, snail bottom.
#include "plugin.hpp"
#include "snail.hpp"
#include <cmath>
#include <random>
#include <algorithm>

struct Crimps : Module {
	enum ParamId { PARAMS_LEN };
	enum InputId { SIGN_INPUT, LOGIC_A_INPUT, LOGIC_B_INPUT, SH_INPUT, TRIG_INPUT, INPUTS_LEN };
	enum OutputId { INV_OUTPUT, HALF_OUTPUT, FULL_OUTPUT, MAX_OUTPUT, MIN_OUTPUT, NOISE_OUTPUT, SH_OUTPUT, OUTPUTS_LEN };

	dsp::SchmittTrigger trigger;
	float sample = 0.f;
	std::mt19937 rng{std::random_device{}()};
	std::normal_distribution<float> nd{0.f, 2.f};

	Crimps() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, 0);
		configInput(SIGN_INPUT, "Sign (audio/CV to invert + rectify)");
		configInput(LOGIC_A_INPUT, "Logic A");
		configInput(LOGIC_B_INPUT, "Logic B");
		configInput(SH_INPUT, "Sample & hold in (normal = noise)");
		configInput(TRIG_INPUT, "S&H trigger");
		configOutput(INV_OUTPUT, "Inverted sign");
		configOutput(HALF_OUTPUT, "Half-rectified sign");
		configOutput(FULL_OUTPUT, "Full-rectified sign");
		configOutput(MAX_OUTPUT, "Max(A, B)");
		configOutput(MIN_OUTPUT, "Min(A, B)");
		configOutput(NOISE_OUTPUT, "Gaussian noise");
		configOutput(SH_OUTPUT, "Sample & hold");
	}

	void process(const ProcessArgs& args) override {
		float noise = std::min(std::max(nd(rng), -5.f), 5.f);

		if (trigger.process(inputs[TRIG_INPUT].getVoltage() / 0.7f))
			sample = inputs[SH_INPUT].getNormalVoltage(noise);

		float sign = inputs[SIGN_INPUT].getVoltage();
		float a = inputs[LOGIC_A_INPUT].getVoltage();
		float b = inputs[LOGIC_B_INPUT].getVoltage();

		outputs[INV_OUTPUT].setVoltage(-sign);
		outputs[HALF_OUTPUT].setVoltage(std::max(0.f, sign));
		outputs[FULL_OUTPUT].setVoltage(std::fabs(sign));
		outputs[MAX_OUTPUT].setVoltage(std::max(a, b));
		outputs[MIN_OUTPUT].setVoltage(std::min(a, b));
		outputs[NOISE_OUTPUT].setVoltage(noise);
		outputs[SH_OUTPUT].setVoltage(sample);
	}
};

struct CrimpsWidget : ModuleWidget {
	CrimpsWidget(Crimps* module) : ModuleWidget() {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/crimps.svg")));

		// two jack columns (x 4.95 / 14.9, measured from the mgm_crimps mm
		// grid); rows: sign in/out 23.5, rect out 36.5, logic in 58,
		// max/min 72.5, S&H in/trig 96.3, noise/SH 110.3
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(4.95f, 23.5f)), module, Crimps::SIGN_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(14.9f, 23.5f)), module, Crimps::INV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(4.95f, 36.5f)), module, Crimps::HALF_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(14.9f, 36.5f)), module, Crimps::FULL_OUTPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(4.95f, 58.f)), module, Crimps::LOGIC_A_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(14.9f, 58.f)), module, Crimps::LOGIC_B_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(4.95f, 72.5f)), module, Crimps::MAX_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(14.9f, 72.5f)), module, Crimps::MIN_OUTPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(4.95f, 96.3f)), module, Crimps::SH_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(14.9f, 96.3f)), module, Crimps::TRIG_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(4.95f, 110.3f)), module, Crimps::NOISE_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(14.9f, 110.3f)), module, Crimps::SH_OUTPUT));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(0.86f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		// small snail bottom-center-right, per the render; PNG aspect 200:110
	}
};

Model* modelCrimps = createModel<Crimps, CrimpsWidget>("crimps");