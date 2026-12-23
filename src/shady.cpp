// karltron Shady — 3-channel attenuator/attenuverter mixer, 6HP
// (karltron.com/shady)
// Hardware: through-hole reproduction of Mutable Instruments Shades, cheaper
// common parts. Behavior per the Shades reference (Audible Instruments VCV):
// unconnected inputs normalize to the internal +5 V reference; each channel
// is an attenuator or an attenuverter (slide switch); the outputs are
// daisy-chained - a channel whose out is unpatched keeps summing into the
// next output, so adjacent groups mix. White LED per channel shows the
// running mix (Karl's panel render).
// Panel per mgm_shady render: black panel, knobs right of a switch column,
// bowtie/triangle mode glyphs, 1/2/3 labels over white LEDs, snail bottom.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include <cmath>
#include <algorithm>

struct Shady : Module {
	enum ParamId { GAIN1_PARAM, GAIN2_PARAM, GAIN3_PARAM, MODE1_PARAM, MODE2_PARAM, MODE3_PARAM, PARAMS_LEN };
	enum InputId { IN1_INPUT, IN2_INPUT, IN3_INPUT, INPUTS_LEN };
	enum OutputId { OUT1_OUTPUT, OUT2_OUTPUT, OUT3_OUTPUT, OUTPUTS_LEN };
	enum LightId { LED1_LIGHT, LED2_LIGHT, LED3_LIGHT, LIGHTS_LEN };

	float out = 0.f;

	Shady() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int c = 0; c < 3; c++) {
			configParam(GAIN1_PARAM + c, 0.f, 1.f, 0.5f, "Channel gain (attenuation / balance)");
			configSwitch(MODE1_PARAM + c, 0.f, 1.f, 1.f, "Channel mode (attenuator / attenuverter)");
			configInput(IN1_INPUT + c, "Channel input (normal +5 V)");
			configOutput(OUT1_OUTPUT + c, "Channel output (daisy-chained mix)");
			configLight(LED1_LIGHT + c);
		}
	}

	void process(const ProcessArgs& args) override {
		out = 0.f;
		for (int c = 0; c < 3; c++) {
			float in = inputs[IN1_INPUT + c].getNormalVoltage(5.f);
			if ((int)params[MODE1_PARAM + c].getValue() == 1)
				in *= 2.f * params[GAIN1_PARAM + c].getValue() - 1.f; // attenuverter
			else
				in *= params[GAIN1_PARAM + c].getValue();              // attenuator
			out += in;
			lights[LED1_LIGHT + c].setBrightness(
				std::min(std::max(std::fabs(out) / 5.f, 0.f), 1.f));
			if (outputs[OUT1_OUTPUT + c].isConnected()) {
				outputs[OUT1_OUTPUT + c].setVoltage(out);
				out = 0.f;
			}
		}
	}
};

struct ShadyWidget : ModuleWidget {
	ShadyWidget(Shady* module) : ModuleWidget(module) {
		setPanel(createPanel(asset::plugin(pluginInstance, "res/shady.svg")));

		// positions from the mgm_shady mm grid: knobs (19,17.5)/(19,37)/(19,56.5),
		// switch column left at x 5, LEDs mid at x 15, in/out jacks x 5.2/24.3
		for (int c = 0; c < 3; c++) {
			float ky = 17.5f + c * 19.5f;
			KarlKnob* g = createParamCentered<KarlKnob>(mm2px(Vec(19.f, ky)), module,
				Shady::ParamId(Shady::GAIN1_PARAM + c));
			addParam(g);
			g->setCol(KCOL_WHITE);
			// saws-style vertical slide switch (Karl), 2-position
			addParam(createParamCentered<SlideSwitch>(mm2px(Vec(5.f, ky + 1.f)), module,
				Shady::ParamId(Shady::MODE1_PARAM + c)));
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(5.2f, 79.5f + c * 14.f)), module,
				Shady::InputId(Shady::IN1_INPUT + c)));
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(24.3f, 79.5f + c * 14.f)), module,
				Shady::OutputId(Shady::OUT1_OUTPUT + c)));
			addChild(createLightCentered<LargeLight<WhiteLight>>(mm2px(Vec(15.f, 79.5f + c * 14.f)),
				module, Shady::LightId(Shady::LED1_LIGHT + c)));
		}

		// big snail bottom-right, per the hardware render (~11-30 x 116-128);
		// light panel -> house black ink
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(10.2f, 116.3f));
		sn->box.size = mm2px(Vec(19.8f, 10.89f));
		addChild(sn);
	}
};

Model* modelShady = createModel<Shady, ShadyWidget>("shady");