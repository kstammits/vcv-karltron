// karltron Shady — 3-channel attenuator/attenuverter mixer, 6HP
// (karltron.com/shady)
// Hardware: through-hole reproduction of Mutable Instruments Shades, cheaper
// common parts. Behavior per the Shades reference (Audible Instruments VCV):
// unconnected inputs normalize to the internal +5 V reference; each channel
// is an attenuator or an attenuverter (slide switch); the outputs are
// daisy-chained - a channel whose out is unpatched keeps summing into the
// next output, so adjacent groups mix. Each channel has a polarity LED pair
// (Karl, Dec 23): green for a positive running mix, red for negative.
// Panel per mgm_shady render: light theme, knobs right of a switch column,
// bowtie/triangle mode glyphs, 1/2/3 labels over the LEDs, snail bottom.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include "led.hpp"
#include <cmath>
#include <algorithm>

struct Shady : Module {
	enum ParamId { GAIN1_PARAM, GAIN2_PARAM, GAIN3_PARAM, MODE1_PARAM, MODE2_PARAM, MODE3_PARAM, PARAMS_LEN };
	enum InputId { IN1_INPUT, IN2_INPUT, IN3_INPUT, INPUTS_LEN };
	enum OutputId { OUT1_OUTPUT, OUT2_OUTPUT, OUT3_OUTPUT, OUTPUTS_LEN };
	// polarity pairs: POS reads the positive half of the running mix, NEG
	// the negative half; the PolarityLed widget maps them to colors
	enum LightId { LED1_POS, LED1_NEG, LED2_POS, LED2_NEG, LED3_POS, LED3_NEG, LIGHTS_LEN };

	float out = 0.f;

	Shady() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		for (int c = 0; c < 3; c++) {
			// range suffix ("-1 to 1" / "0 to 1") is appended in the widget's
			// step() from the mode switch; "balance" dropped (Karl, Dec 23)
			configParam(GAIN1_PARAM + c, 0.f, 1.f, 0.5f, "Gain");
			configSwitch(MODE1_PARAM + c, 0.f, 1.f, 1.f, "Mode (attenuator/attenuverter)");
			configInput(IN1_INPUT + c, "In (normal +5 V)");
			configOutput(OUT1_OUTPUT + c, "Out (daisy-chained)");
			configLight(LED1_POS + 2 * c);
			configLight(LED1_NEG + 2 * c);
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
			float mix = out / 5.f;
			lights[LED1_POS + 2 * c].setBrightness(std::min(std::max(mix, 0.f), 1.f));
			lights[LED1_NEG + 2 * c].setBrightness(std::min(std::max(-mix, 0.f), 1.f));
			if (outputs[OUT1_OUTPUT + c].isConnected()) {
				outputs[OUT1_OUTPUT + c].setVoltage(out);
				out = 0.f;
			}
		}
	}
};

struct ShadyWidget : ModuleWidget {
	ShadyWidget(Shady* module) : ModuleWidget() {
		setModule(module);
		setPanel(createKarltronPanel("shady"));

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
			// polarity LED: hand-drawn disk over the POS/NEG light halves
			PolarityLed* led = new PolarityLed();
			led->module = module;
			led->posId = Shady::LED1_POS + 2 * c;
			led->negId = Shady::LED1_NEG + 2 * c;
			led->box.size = mm2px(Vec(6.f, 6.f));
			led->box.pos = mm2px(Vec(15.f, 79.5f + c * 14.f)).minus(led->box.size.div(2));
			addChild(led);
		}
		// big snail bottom-right, per the hardware render (~11-30 x 116-128);
		// light panel -> house black ink
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(9.6f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);
	}

	// gain tooltip reports the range the knob actually sweeps in the current
	// mode: attenuverter -1..1, attenuator 0..1 (Karl, Dec 23)
	float lastMode[3] = { -1.f, -1.f, -1.f };

	void step() override {
		// Step the widget tree first: ThemedSvgPanel swaps light/dark in its
		// own step(), and overriding step() here without the base call used
		// to starve it, leaving Shady stuck on whatever theme it loaded with
		// (Karl, Dec 24).
		Widget::step();
		// -t capture and browser previews build widgets with a null module
		if (!module) return;
		for (int c = 0; c < 3; c++) {
			float m = module->params[Shady::MODE1_PARAM + c].getValue();
			if (m == lastMode[c]) continue;
			lastMode[c] = m;
			module->getParamQuantity(Shady::GAIN1_PARAM + c)->name =
				m ? "Gain (-1 to 1)" : "Gain (0 to 1)";
		}
	}
};

Model* modelShady = createModel<Shady, ShadyWidget>("shady");