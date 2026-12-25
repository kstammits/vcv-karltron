// karltron DCCF - 2-channel DC CV offset controller (karltron.com/dccf).
// Hardware: six channels of +/-3 V offset on 60 mm long-throw faders, on a
// purple board with a white hash at mid-travel, black slider caps with white
// marks, a red/green LED per channel showing output polarity, and a small
// slide switch at the bottom of each fader that moves the bottom of its
// range from -3 V (bipolar) to 0 V (unipolar, "extra precision"). This is
// the 2-channel panel version (8 HP, Karl Dec 24: wider fader caps, range
// switches laid horizontal and labeled - / + - left bipolar, right unipolar,
// LED brightness follows the level, standard snail) - instantiate
// three copies for the full six-channel board.
#include "plugin.hpp"
#include "switches.hpp"
#include "snail.hpp"
#include "led.hpp"

// Panel geometry constants (mm), shared by the panel art and the widget:
// slot runs y 32..106 (74 mm - Karl Dec 24: taller, using the panel space
// the removed "out"/"2ch" prints freed), cap 12 mm tall, so 62 mm of
// travel. Cap is
// 12 mm wide on the 8HP panel (Karl Dec 24: wider knobs there); the widget
// box is 13 mm wide so the cap never overflows its hit area.
static const float DCCF_SLOT_TOP = 32.f;
static const float DCCF_SLOT_H = 74.f;
static const float DCCF_CAP_H = 12.f;
static const float DCCF_CAP_W = 12.f;
static const float DCCF_BOX_W = 13.f;

// The fader cap: black rounded slider with a white mark across the middle
// (hardware: "black slider caps with white marks"), riding the purple slot
// the panel draws. Click anywhere on the slot and the cap jumps to the
// finger; drag is 1:1 with the mouse; scroll for fine; double-click snaps
// to center (0 V in bipolar).
struct KarlFader : ParamWidget {
	bool dragging = false;

	void drawLayer(const DrawArgs& args, int layer) override {
		if (layer != 1) return;
		// quantity is null while browser previews set up (crash lesson)
		ParamQuantity* pq = getParamQuantity();
		float v = 0.5f;
		if (pq && pq->getMaxValue() > pq->getMinValue())
			v = (pq->getValue() - pq->getMinValue()) / (pq->getMaxValue() - pq->getMinValue());
		// box covers the slot: 13 mm wide, slot height
		float S = box.size.y / DCCF_SLOT_H; // px per mm
		float capW = DCCF_CAP_W * S, capH = DCCF_CAP_H * S;
		float travel = box.size.y - capH;
		float cx = box.size.x / 2.f;
		float cy = capH / 2.f + (1.f - v) * travel;
		// black cap, rounded, faint top sheen (house gloss language)
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, cx - capW / 2.f, cy - capH / 2.f, capW, capH, 1.7f * S);
		nvgFillColor(args.vg, nvgRGBA(0x14, 0x14, 0x14, 255));
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		nvgMoveTo(args.vg, cx - capW / 2.f + 1.3f * S, cy - capH / 2.f + 0.9f * S);
		nvgLineTo(args.vg, cx + capW / 2.f - 1.3f * S, cy - capH / 2.f + 0.9f * S);
		nvgStrokeColor(args.vg, nvgRGBA(0xff, 0xff, 0xff, 60));
		nvgStrokeWidth(args.vg, 0.5f * S);
		nvgLineCap(args.vg, NVG_ROUND);
		nvgStroke(args.vg);
		// white mark across the middle
		nvgBeginPath(args.vg);
		nvgRoundedRect(args.vg, cx - 3.1f * S, cy - 0.5f * S, 6.2f * S, 1.f * S, 0.5f * S);
		nvgFillColor(args.vg, nvgRGBA(0xf2, 0xf0, 0xea, 255));
		nvgFill(args.vg);
	}

	void onButton(const ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		if (e.action == GLFW_PRESS) {
			e.consume(this); // become the drag target so onDragMove fires
			dragging = true;
			// click jumps the cap to the finger (e.pos is widget-relative)
			float S = box.size.y / DCCF_SLOT_H;
			float capH = DCCF_CAP_H * S;
			float travel = box.size.y - capH;
			float v = 1.f - (e.pos.y - capH / 2.f) / travel;
			pq->setValue(std::max(0.f, std::min(1.f, v)));
		}
		else if (e.action == GLFW_RELEASE) {
			dragging = false;
		}
	}

	void onDragMove(const DragMoveEvent& e) override {
		if (!dragging) return;
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		// 1:1 relative drag: mouse up = value up, full range over the travel
		float S = box.size.y / DCCF_SLOT_H;
		float travel = box.size.y - DCCF_CAP_H * S;
		float v = pq->getValue() - e.mouseDelta.y / travel;
		pq->setValue(std::max(0.f, std::min(1.f, v)));
	}

	void onDragEnd(const DragEndEvent& e) override {
		dragging = false;
	}

	void onHoverScroll(const HoverScrollEvent& e) override {
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		float v = pq->getValue() + (float)e.scrollDelta.y * 0.015f;
		pq->setValue(std::max(0.f, std::min(1.f, v)));
		e.consume(this);
	}

	void onDoubleClick(const DoubleClickEvent& e) override {
		ParamQuantity* pq = getParamQuantity();
		if (!pq) return;
		pq->setValue(0.5f); // center = 0 V in bipolar
		e.consume(this);
	}
};

struct Dccf : Module {
	enum ParamId {
		FADER1_PARAM,
		FADER2_PARAM,
		MODE1_PARAM, // 0 = bipolar (-3..+3 V, switch left, labeled -), 1 = unipolar (0..+3 V, right, +)
		MODE2_PARAM,
		PARAM_LEN
	};
	enum InputId {
		INPUT_LEN
	};
	enum OutputId {
		OUT1,
		OUT2,
		OUTPUT_LEN
	};
	// each polarity LED is a pair of light halves: green = LEDn, red = LEDn+1,
	// read by the house PolarityLed widget (led.hpp)
	enum LightId {
		LED1,
		LED1_RED,
		LED2,
		LED2_RED,
		LIGHTS_LEN
	};

	Dccf() {
		config(PARAM_LEN, INPUT_LEN, OUTPUT_LEN, LIGHTS_LEN);
		configParam(FADER1_PARAM, 0.f, 1.f, 0.5f, "CH1 offset (-3 to +3 V)");
		configParam(FADER2_PARAM, 0.f, 1.f, 0.5f, "CH2 offset (-3 to +3 V)");
		configParam(MODE1_PARAM, 0.f, 1.f, 0.f, "CH1 range (bipolar / unipolar)");
		configParam(MODE2_PARAM, 0.f, 1.f, 0.f, "CH2 range (bipolar / unipolar)");
	}

	// tooltip range follows the slide switch, the Shady gain-name pattern
	float lastUni[2] = { -1.f, -1.f };

	void step() override {
		Module::step();
		for (int c = 0; c < 2; c++) {
			float f = params[FADER1_PARAM + c].getValue();
			// switch right (value 1) = unipolar 0..+3 V, left (0) = bipolar
			bool uni = params[MODE1_PARAM + c].getValue() > 0.5f;
			float v = uni ? f * 3.f : f * 6.f - 3.f;
			outputs[OUT1 + c].setVoltage(v);
			// polarity LED: gradual (Karl Dec 24) - the lit half brightens
			// with |level|: green above 0, red below, dark at 0
			bool neg = v < -0.001f;
			float mag = std::min(1.f, std::fabs(v) / 3.f);
			lights[LED1 + 2 * c].setBrightness(neg ? 0.f : mag);
			lights[LED1 + 2 * c + 1].setBrightness(neg ? mag : 0.f);
			// keep the hover tooltip honest about the swept range
			if (uni != lastUni[c]) {
				lastUni[c] = uni;
				getParamQuantity(FADER1_PARAM + c)->name = uni
					? (c ? "CH2 offset (0 to +3 V)" : "CH1 offset (0 to +3 V)")
					: (c ? "CH2 offset (-3 to +3 V)" : "CH1 offset (-3 to +3 V)");
			}
		}
	}
};

struct DccfWidget : ModuleWidget {
	DccfWidget(Dccf* module) {
		setModule(module);
		// DCCF keeps its purple panel in both themes (Karl, Dec 24): a plain
		// light-only panel with no dark twin, so the dark-panels toggle never
		// grays the purple board.
		setPanel(createPanel<app::SvgPanel>(
			asset::plugin(pluginInstance, "res/dccf.svg")));

		// range switches laid horizontal (Karl Dec 24): thumb left = 0
		// (unipolar 0..+3 V), thumb right = + (bipolar -3..+3 V); 9x6 mm
		// box centered on the switch spot, same pattern as the TM2 toggle
		SlideSwitch* s1 = createParam<SlideSwitch>(mm2px(Vec(10.16f, 111.1f)), module, Dccf::MODE1_PARAM);
		s1->horizontal = true;
		s1->box.size = mm2px(Vec(9.f, 6.f));
		s1->box.pos = s1->box.pos.minus(s1->box.size.div(2.f));
		addParam(s1);
		SlideSwitch* s2 = createParam<SlideSwitch>(mm2px(Vec(30.48f, 111.1f)), module, Dccf::MODE2_PARAM);
		s2->horizontal = true;
		s2->box.size = mm2px(Vec(9.f, 6.f));
		s2->box.pos = s2->box.pos.minus(s2->box.size.div(2.f));
		addParam(s2);

		// faders: createParam wires module + paramId - a bare `new` left the
		// param quantity null, every handler bailed on its null-guard, and
		// the cap sat frozen at center (Karl's "wouldn't move at all", Dec
		// 24). Box 13 mm wide x slot height, centered on the slot; cap jumps to the finger,
		// drag is 1:1, scroll fine, double-click center.
		KarlFader* f1 = createParam<KarlFader>(mm2px(Vec(10.16f, DCCF_SLOT_TOP + DCCF_SLOT_H / 2.f)), module, Dccf::FADER1_PARAM);
		f1->box.size = mm2px(Vec(DCCF_BOX_W, DCCF_SLOT_H));
		f1->box.pos = f1->box.pos.minus(f1->box.size.div(2.f));
		addParam(f1);
		KarlFader* f2 = createParam<KarlFader>(mm2px(Vec(30.48f, DCCF_SLOT_TOP + DCCF_SLOT_H / 2.f)), module, Dccf::FADER2_PARAM);
		f2->box.size = mm2px(Vec(DCCF_BOX_W, DCCF_SLOT_H));
		f2->box.pos = f2->box.pos.minus(f2->box.size.div(2.f));
		addParam(f2);

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.16f, 18.5f)), module, Dccf::OUT1));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(30.48f, 18.5f)), module, Dccf::OUT2));

		// polarity LEDs: the house hand-drawn bicolor disk (led.hpp), over
		// the POS/NEG light halves - Rack's own two-color tint stays amber
		PolarityLed* led1 = new PolarityLed();
		led1->module = module;
		led1->posId = Dccf::LED1;
		led1->negId = Dccf::LED1_RED;
		led1->box.pos = mm2px(Vec(10.16f, 27.3f)).minus(led1->box.size.div(2));
		addChild(led1);
		PolarityLed* led2 = new PolarityLed();
		led2->module = module;
		led2->posId = Dccf::LED2;
		led2->negId = Dccf::LED2_RED;
		led2->box.pos = mm2px(Vec(30.48f, 27.3f)).minus(led2->box.size.div(2));
		addChild(led2);

		// snail bottom center, standard size (Karl Dec 24: a bit larger),
		// white ink on the purple board
		SnailWidget* sn = new SnailWidget();
		sn->white = true;
		sn->box.pos = mm2px(Vec(11.02f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);
	}
};

Model* modelDccf = createModel<Dccf, DccfWidget>("dccf");
