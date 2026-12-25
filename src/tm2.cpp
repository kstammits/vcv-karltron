// karltron TM2 — dual random-voltage sequencer, TM-inspired (karltron.com/tm2)
// Karl's own design; the Arduino Nano firmware (github.com/kstammits/
// ArduinoEurorack TM2) is the behavioral spec, ported here sample-accurate:
//   - Turing mode: per step, the running value may be replaced by a random one;
//     full CW prob = 50% flip rate (firmware: P > random(0,2048))
//   - Pattern (deterministic) mode: Prob knob = start position in a 256-note
//     script (SEQMEM tables, verbatim from the firmware)
//   - Length knob = 1..32 steps; Atten = passive output attenuator
//   - left trig normals to right: B trig follows A when B is unconnected
//   - DAC 12-bit 0..4095 -> 0..5 V out; LED flashes on each step
// Panel per ModularGrid render: 2 cols x 3 rows of metal-top knobs, mode
// toggles, green LEDs, trig + out jacks, snail bottom.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include "tm2seqmem.hpp"
#include <random>

struct TMChannel {
	int mem[32];
	int step = 0;
	float outV = 0.f;
	bool trigPrev = false;
	bool fired = false;

	TMChannel() {
		for (int i = 0; i < 32; i++) mem[i] = 1 + (int)(random::uniform() * 4093.f);
		fired = true; // firmware pretends one trigger on bootup
	}
};

// Length display: show the real step count (1..32) instead of the raw 0..1
// knob value. Same formula the model uses for patLen (firmware POT/32+1), so
// the tooltip always reads what the sequencer is actually on.
// Rack formats the value with %g, where precision = SIGNIFICANT DIGITS
// (0 -> 1 digit -> "1e+01" at 10, and 15 would round to "2e+01"). Steps are
// integers 1..32, so 2 significant digits renders every value as a plain
// integer, no scientific notation, no rounding.
struct LenQuantity : ParamQuantity {
	LenQuantity() {
		displayPrecision = 2;
	}

	float getDisplayValue() override {
		return (float)((int)(getValue() * 1023.f / 32.f) + 1);
	}

	void setDisplayValue(float displayValue) override {
		int s = math::clamp((int)(displayValue + 0.5f), 1, 32);
		// mid-step of that step's value band, so floor() lands back on s-1
		setImmediateValue(((float)(s - 1) + 0.5f) * 32.f / 1023.f);
	}
};

struct TM2 : Module {
	enum ParamId {
		PROB_A, LEN_A, ATT_A, MODE_A,
		PROB_B, LEN_B, ATT_B, MODE_B,
		DISP, // sneaky bottom slide switch: lights the memory screen
		PARAMS_LEN
	};
	enum InputId { TRIG_A_INPUT, TRIG_B_INPUT, INPUTS_LEN };
	enum OutputId { OUT_A_OUTPUT, OUT_B_OUTPUT, OUTPUTS_LEN };
	enum LightId { LED_A, LED_B, LIGHTS_LEN };

	TMChannel chA, chB;

	TM2() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(PROB_A, 0.f, 1.f, 0.f, "Probability of change");
		configParam<LenQuantity>(LEN_A, 0.f, 1.f, 0.25f, "Sequence length", " steps");
		configParam(ATT_A, 0.f, 1.f, 1.f, "Output attenuation");
		configSwitch(MODE_A, 0.f, 1.f, 0.f, "Mode (turing / pattern)");
		configParam(PROB_B, 0.f, 1.f, 0.f, "Probability of change");
		configParam<LenQuantity>(LEN_B, 0.f, 1.f, 0.25f, "Sequence length", " steps");
		configParam(ATT_B, 0.f, 1.f, 1.f, "Output attenuation");
		configSwitch(MODE_B, 0.f, 1.f, 0.f, "Mode (turing / pattern)");
		configSwitch(DISP, 0.f, 1.f, 0.f, "Memory screen (sneaky toggle)");
		configInput(TRIG_A_INPUT, "Trig A");
		configInput(TRIG_B_INPUT, "Trig B (normalled from A)");
		configOutput(OUT_A_OUTPUT, "Out A (0 .. 5 V)");
		configOutput(OUT_B_OUTPUT, "Out B (0 .. 5 V)");
	}

	// one firmware trigger: advance, maybe re-randomize, latch the output
	void step(TMChannel& c, const int* script, float prob, float lenP, bool pattern,
		float atten, float& flash) {
		int patLen = (int)(lenP * 1023.f / 32.f) + 1; // firmware: POT/32+1
		c.step = (c.step + 1) % patLen;
		int val;
		if (pattern) {
			int base = (int)(prob * 1023.f) / 4; // firmware: P/4, 0..255
			int ii = (base + c.step) % 256;
			val = script[ii];
		} else {
			// full CW = 50% flip; prob knob scales the 0..2048 threshold
			if (random::uniform() < prob * 0.5f) {
				c.mem[c.step] = 1 + (int)(random::uniform() * 4093.f);
			}
			val = c.mem[c.step];
		}
		c.outV = (val / 4095.f) * 5.f * atten;
		flash = 1.f;
	}

	void process(const ProcessArgs& args) override {
		// trig B normalled from A when unconnected
		float tA = inputs[TRIG_A_INPUT].getVoltage();
		float tB = inputs[TRIG_B_INPUT].isConnected()
			? inputs[TRIG_B_INPUT].getVoltage()
			: tA;
		bool hiA = tA > 1.f, hiB = tB > 1.f;
		bool edgeA = hiA && !chA.trigPrev, edgeB = hiB && !chB.trigPrev;
		chA.trigPrev = hiA;
		chB.trigPrev = hiB;

		float flashA = 0.f, flashB = 0.f;
		if (chA.fired || edgeA) {
			step(chA, SEQMEM1, params[PROB_A].getValue(), params[LEN_A].getValue(),
				params[MODE_A].getValue() > 0.5f, params[ATT_A].getValue(), flashA);
			chA.fired = false;
		}
		if (chB.fired || edgeB) {
			step(chB, SEQMEM2, params[PROB_B].getValue(), params[LEN_B].getValue(),
				params[MODE_B].getValue() > 0.5f, params[ATT_B].getValue(), flashB);
			chB.fired = false;
		}
		outputs[OUT_A_OUTPUT].setVoltage(chA.outV);
		outputs[OUT_B_OUTPUT].setVoltage(chB.outV);
		lights[LED_A].setSmoothBrightness(flashA, args.sampleTime);
		lights[LED_B].setSmoothBrightness(flashB, args.sampleTime);
	}
};

// scalar mm -> px (mm2px only takes a Vec)
static float MM(float v) { return mm2px(Vec(v, v)).x; }

// Sneaky memory screen (Karl): a tiny pixel display in the empty band under
// the Length knobs, lit by the unlabeled horizontal slide switch on the
// bottom screw-hole line. Both channels get a band
// of 32 bar-graph pixels (one per step): the value the step latches - turing:
// the channel's own mem cell, pattern: the script note at (base + step).
// Phosphor green, current step lit white. Draw-only: no onButton, clicks fall
// through to whatever is underneath.
struct Tm2Screen : TransparentWidget {
	TM2* m = nullptr;

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		// null m = library/browser preview (no module): never draw there
		bool on = m && m->params[TM2::DISP].getValue() > 0.5f;
		if (!on) return;
		float W = box.size.x, H = box.size.y;
		// bezel + dark glass
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, 0, 0, W, H, MM(0.8f));
		nvgFillColor(args.vg, nvgRGBA(0x0d, 0x12, 0x0e, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, MM(0.3f), MM(0.3f),
			W - MM(0.6f), H - MM(0.6f), MM(0.6f));
		nvgStrokeColor(args.vg, nvgRGBA(0x3c, 0x46, 0x3e, 255));
		nvgStrokeWidth(args.vg, MM(0.25f));
		nvgStroke(args.vg);

		const float CP = MM(1.1f), PR = MM(0.7f), PX = MM(0.6f); // column/row pitch, pixel size
		const float x0 = (W - 31.f * CP - PX) / 2.f;
		for (int ch = 0; ch < 2; ch++) {
			TMChannel& c = ch ? m->chB : m->chA;
			float prob = m->params[TM2::PROB_A + ch * 4].getValue();
			float lenP = m->params[TM2::LEN_A + ch * 4].getValue();
			bool pattern = m->params[TM2::MODE_A + ch * 4].getValue() > 0.5f;
			int patLen = (int)(lenP * 1023.f / 32.f) + 1;
			int base = (int)(prob * 1023.f) / 4;
			const int* script = ch ? SEQMEM2 : SEQMEM1;
			// left channel (A) on top by Karl's convention
			float yBot = MM(ch ? 6.0f : 2.6f); // bottom of this channel's band
			for (int i = 0; i < 32; i++) {
				float x = x0 + i * CP;
				bool live = i < patLen;
				int val = pattern ? script[(base + i) % 256] : c.mem[i];
				int h = live ? 1 + (int)((val / 4095.f) * 3.f) : 0;
				if (h > 4) h = 4;
				bool cur = live && i == c.step;
				// dim base pixel so the grid reads even at zero
				nvgBeginPath(args.vg);
				nvgRect(args.vg, x, yBot, PX, PX);
				nvgFillColor(args.vg,
					nvgRGBA(cur ? 0x3e : 0x16, cur ? 0x5a : 0x22, cur ? 0x42 : 0x1a, 255));
				nvgFill(args.vg);
				for (int p = 0; p < h; p++) {
					nvgBeginPath(args.vg);
					nvgRect(args.vg, x, yBot - p * PR, PX, PX);
					if (cur) {
						nvgFillColor(args.vg, nvgRGBA(0xe8, 0xff, 0xec, 255));
					}
					else {
						// brighter toward the top of the bar
						int g = 150 + (int)(p * 16.f);
						if (g > 214) g = 214;
						nvgFillColor(args.vg, nvgRGBA(0x56, (unsigned char)g, 0x79, 255));
					}
					nvgFill(args.vg);
				}
			}
		}
	}
};

struct TM2Widget : ModuleWidget {
	TM2Widget(TM2* module) : ModuleWidget() {
		setModule(module);
		setPanel(createKarltronPanel("tm2"));
		// snail is board print under the widgets: drawn in draw() (the layer-0
		// pass) so the panel paints first and every widget - jacknut included -
		// lands on top, the way the hardware stacks print under the jacknut
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(11.02f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

		const float xs[2] = {11.f, 29.f};
		const float ys[3] = {22.f, 45.f, 68.f};
		for (int c = 0; c < 2; c++) {
			addParam(createParamCentered<MetalKnob>(mm2px(Vec(xs[c], ys[0])), module, TM2::PROB_A + c * 4));
			addParam(createParamCentered<MetalKnob>(mm2px(Vec(xs[c], ys[1])), module, TM2::LEN_A + c * 4));
			addParam(createParamCentered<MetalKnob>(mm2px(Vec(xs[c], ys[2])), module, TM2::ATT_A + c * 4));
		}

		for (int c = 0; c < 2; c++) {
			LeverSwitch* m = createParamCentered<LeverSwitch>(mm2px(Vec(xs[c], 86.f)), module, TM2::MODE_A + c * 4);
			addParam(m);
			m->positions = 2;
			addChild(createLightCentered<MediumLight<GreenLight>>(mm2px(Vec(xs[c], 96.f)), module, TM2::LED_A + c));
			addInput(createInputCentered<PJ301MPort>(mm2px(Vec(xs[c], 106.f)), module, TM2::TRIG_A_INPUT + c));
			addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(xs[c], 117.f)), module, TM2::OUT_A_OUTPUT + c));
		}


		// sneaky feature toggle: unlabeled slide switch laid horizontal on the
		// bottom screw-hole line; on = the memory screen lights the band under
		// the Length knobs
		SlideSwitch* sw = createParam<SlideSwitch>(mm2px(Vec(20.32f, 125.5f)), module, TM2::DISP);
		sw->horizontal = true;
		sw->box.size = mm2px(Vec(9.f, 6.f));
		sw->box.pos = sw->box.pos - sw->box.size.div(2.f);
		addParam(sw);
		Tm2Screen* scr = new Tm2Screen();
		// taller band, up to 52.7: overwrites the "Length" print (Karl okays
		// it) for room; stays clear of the Atten knob tops at 60
		scr->box.pos = mm2px(Vec(1.5f, 52.7f));
		scr->box.size = mm2px(Vec(37.6f, 7.2f));
		scr->m = module;
		addChild(scr);
	}
};

Model* modelTM2 = createModel<TM2, TM2Widget>("tm2");