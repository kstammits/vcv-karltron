// karltron Tube — characterful waveshaping VCA, 6HP (karltron.com/tube)
// Hardware: Jan6418 tube + TL072/TL072/TL072 + LM13700 OTA + MMBT3906 PNP
// pairs. IN -> pre-tube VCA (exponential, 3906+LM13700) -> tube stage
// (wave cv sets the grid voltage, bending the wave around a centerpoint)
// -> post-tube VCA (exponential) -> OUT, up to 20 Vpp. Three cv jacks
// (in cv / wave / out cv) each with a ±12 V offset pot (RV1-3 B100K):
// fully mute, baseline for an envelope, or blast it. SW1 (ON-ON) feeds the
// output back through a diode censor into the input - phase-canceling and
// quiet at many settings, glitchy self-resonance in the sweet spots.
// Five LEDs under the panel light the tube (BOM D1-D5), per Karl: drawn
// as wide glow halos that illuminate the tube rather than showing a lens
// dot. The reds pulse with the in/out cv levels and the blue with the
// wave, all dark at negative voltage; amber is always on; green follows
// the feedback-path audio when feed is on. Corners: in cv lower left, out
// cv upper right, wave lower right, amber upper left. Panel per the
// hardware headshot + the night-mode photo: micro DotKnobs (Mixer's),
// vertical tube window, snail.
// Digital render: strong exponential VCAs 2^(v/2) (unity at 0 V, 32x at
// 10 V, 1/64 at -12 V = "completely muted"); the wave knob + cv add
// -12..+12 to the ancillary grid - north (~0 V) is the clean VCA, other
// values pull the wave into a "magnetic" drift; a TL072 phase inversion
// slams the output to the opposite rail when the swing would go near the
// negative rail - harsh square notch in the wave peak; diode censor
// (tanh clamp ~0.65 V) + 8 kHz one-pole, inverted and fed back at the
// input node so it cancels and re-enters the tube (Karl).
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include "switches.hpp"
#include <cmath>
#include <random>
#include <algorithm>

struct Tube : Module {
	enum ParamId { OFF_IN_PARAM, OFF_WAVE_PARAM, OFF_OUT_PARAM, FEED_PARAM, PARAMS_LEN };
	enum InputId { IN_INPUT, CVIN_INPUT, CVWAVE_INPUT, CVOUT_INPUT, INPUTS_LEN };
	enum OutputId { OUT_OUTPUT, OUTPUTS_LEN };
	enum LightId { LED_AMBER, LED_IN, LED_WAVE, LED_OUT, LED_FEED, LIGHTS_LEN };

	float fbLP = 0.f;   // one-pole in the feedback loop (the phase)
	float wob = 0.f;    // slow tube operating-point drift
	bool inv = false;   // TL072 phase inversion latch
	std::mt19937 rng{std::random_device{}()};
	std::uniform_real_distribution<float> ud{-1.f, 1.f};

	Tube() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configParam(OFF_IN_PARAM, -12.f, 12.f, 0.f, "in cv offset (±12 V)");
		configParam(OFF_WAVE_PARAM, -12.f, 12.f, 0.f, "wave cv offset (±12 V)");
		configParam(OFF_OUT_PARAM, -12.f, 12.f, 0.f, "out cv offset (±12 V)");
		configSwitch(FEED_PARAM, 0.f, 1.f, 0.f, "Feed (up = out back through the diode into in)");
		configInput(IN_INPUT, "Audio in");
		configInput(CVIN_INPUT, "in cv (pre-tube VCA control)");
		configInput(CVWAVE_INPUT, "wave cv (tube grid: bends the wave)");
		configInput(CVOUT_INPUT, "out cv (post-tube VCA control)");
		configOutput(OUT_OUTPUT, "Out (up to 20 Vpp)");
		configLight(LED_AMBER);
		configLight(LED_IN);
		configLight(LED_WAVE);
		configLight(LED_OUT);
		configLight(LED_FEED);
	}

	// Strong exponential VCA law (3906 + LM13700), Karl: "the in and out
	// knobs run 'strong' vcas so the level is widely controlled". Positive
	// side 2^(v/2): unity at 0 V, ~32x at 10 V. Negative side 2^v (1 V/oct,
	// the classic rate): full CCW (-12 V) lands at ~1/4096 = -72 dB, truly
	// closed - Karl: at 2^(v/2) the -36 dB floor still leaked through.
	// "Set low a clean VCA, set high smash it" (karltron.com/tube).
	static float vcaG(float v) {
		v = std::min(std::max(v, -12.f), 10.f);
		return std::pow(2.f, v < 0.f ? v : 0.5f * v);
	}

	void process(const ProcessArgs& args) override {
		float dt = args.sampleTime;

		// (cvin/cwv/cvout, not cin/cout: those are the C++ stream names)
		float cvin = inputs[CVIN_INPUT].getVoltage() + params[OFF_IN_PARAM].getValue();
		float cwv = inputs[CVWAVE_INPUT].getVoltage() + params[OFF_WAVE_PARAM].getValue();
		float cvout = inputs[CVOUT_INPUT].getVoltage() + params[OFF_OUT_PARAM].getValue();
		bool fbOn = params[FEED_PARAM].getValue() > 0.5f;

		// tube wobble: the operating point drifts slowly, "analog and
		// imperfect" - a smoothed random walk, clamped to a gentle range.
		// Noise scales with sqrt(dt) (proper random-walk scaling): scaling
		// by dt shrank the wander to ~0.01 V at 44.1 kHz, inaudible.
		wob += ud(rng) * std::sqrt(dt) * 0.47f;
		wob *= std::expf(-dt / 1.7f);
		wob = std::min(std::max(wob, -0.8f), 0.8f);

		// feed switch routes the output back into the input (Karl), summed
		// at the input node before the input VCA so the in-cv knob still
		// holds the loop gain; diode censor (~±0.65 V) then an 8 kHz
		// one-pole, inverted (Karl) so it cancels against the input and
		// the result runs back through the tube on its own - literally
		// feeding the output to the input: cancellation plus a second
		// dose of the shaping.
		float xin = inputs[IN_INPUT].getVoltage();
		if (fbOn) {
			float d = std::tanhf(outputs[OUT_OUTPUT].getVoltage() / 0.65f) * 0.65f;
			fbLP += (d - fbLP) * std::min(1.f, 2.f * (float)M_PI * 8000.f * dt);
			xin -= fbLP * 0.85f;
		}
		else {
			fbLP = 0.f; // switch off: the section is dead, start clean on
		}
		float x = xin * vcaG(cvin);

		// wave = the grid voltage on the tube's ancillary grid (knob + cv
		// jack summed, -12..+12). Karl: north (~0 V) is the clean VCA; the
		// wave amount drives the signal toward the rails so it runs into
		// the nonlinearities - hard-clip at +9 and the phase-inversion
		// notch at -7.
		float g = std::min(std::max(cwv, -12.f), 12.f);
		float d = std::fabsf(g) / 12.f;
		float bend = g / 12.f;
		// drive = 1..4x off north: pushes the peaks toward clip / the
		// notch, bends the two halves unequal (+/-40%, site) and lets the
		// operating point wander ("magnetic drift"). North stays clean.
		float drive = 1.f + 3.f * d;
		float xi = x * drive * (1.f + bend * 0.4f * (x > 0.f ? 1.f : -1.f)) + wob * d;

		// TL072 phase inversion (Karl): the amp stays linear and clean
		// until the swing would go near the negative rail, then it flips
		// over - the output slams to the opposite rail, a harsh square
		// notch in the wave peak, until the signal comes back inside the
		// rail (small hysteresis so it doesn't chatter). Positive peaks
		// just hard-clip at the rail.
		const float TRIP = -7.f, HOLD = -6.f, RAIL = 9.f;
		float y;
		if (inv) {
			y = RAIL;
			if (xi > HOLD) inv = false;
		}
		else if (xi < TRIP) {
			inv = true;
			y = RAIL;
		}
		else {
			y = std::min(std::max(xi, -RAIL), RAIL);
		}

		outputs[OUT_OUTPUT].setVoltage(std::min(std::max(y * vcaG(cvout), -10.f), 10.f));

		// LEDs per Karl: under the panel, shining across the tube; the reds
		// pulse with the in/out cv levels and the blue with the wave (knob +
		// jack summed, the real grid voltage), all dark at negative voltage;
		// amber always on; green follows the feedback-path audio when feed
		// is on (Karl couldn't see them at the old dim levels - the site's
		// "very little current" note no longer governs the brightness)
		lights[LED_AMBER].setBrightness(0.85f);
		// reds use a sqrt curve (Karl: light up sooner, lower threshold):
		// visibly lit by ~1 V instead of only near full scale at 6 V
		lights[LED_IN].setBrightness(std::sqrt(std::min(std::max(cvin, 0.f) / 6.f, 1.f)));
		lights[LED_WAVE].setBrightness(std::min(std::max(cwv, 0.f) / 10.f, 1.f) * 0.95f);
		lights[LED_OUT].setBrightness(std::sqrt(std::min(std::max(cvout, 0.f) / 6.f, 1.f)));
		lights[LED_FEED].setBrightness(fbOn ? std::min(std::fabsf(fbLP) / 0.65f, 1.f) * 0.7f : 0.f);
	}
};

// The tube window cutout in panel mm, matching the tube panel art (the
// dark glass slot at x 11.44-19.04, y 16-52). Glow halos are clipped to
// it: neighboring halos overlap across the slot by design, but the spill
// onto the panel face read as light shining through the panel once the
// face is graphite (Karl, dark theme round).
static const Vec kWindowPos(11.44f, 16.f);
static const Vec kWindowSize(7.6f, 36.f);

// Glow-only light: a wide radial halo, no lens - Karl wants to see the
// tube lit ("wider brightness halo ... rather than see the LED"). Same
// module-light binding as the SDK lights; the lens draw is suppressed and
// the halo is a radial gradient over a 24 mm box, so neighboring halos
// overlap and wash the whole window.
struct TubeGlow : ModuleLightWidget {
	int rgb = 0xffb05c; // plain (non-premultiplied) glow color

	void drawLight(const DrawArgs& args) override {}

	void drawHalo(const DrawArgs& args) override {
		engine::Light* l = getLight(0);
		float b = l ? l->getBrightness() : 0.f;
		if (b <= 0.02f) return;
		Vec c = box.size.div(2.f);
		// nvgRGBA() premultiplies - assigning .a by hand left the gradient
		// stops un-premultiplied and stacked draw layers blew the halo out
		// to a huge white circle (Karl)
		// cap 180 not 90: Karl - "way too dim, I can't see them"; cap 200
		// + a mid stop so the colored core is big and saturated, not a
		// pale dot (Karl: "saturation and lighting area look too small")
		NVGcolor a = nvgRGBA((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff,
			(unsigned char)(200.f * b));
		NVGcolor m = nvgRGBA((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff,
			(unsigned char)(110.f * b));
		NVGcolor z = nvgRGBA((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff, 0);
		// this nanovg has no gradient stops: two stacked radials (core to
		// 55%, then falloff to the rim) shape the same saturated wash
		float r = box.size.x / 2.f;
		// keep the wash inside the window cutout (see kWindowPos above)
		Vec slot = mm2px(kWindowPos) - box.pos;
		Vec slotSize = mm2px(kWindowSize);
		nvgScissor(args.vg, slot.x, slot.y, slotSize.x, slotSize.y);
		NVGpaint p = nvgRadialGradient(args.vg, c.x, c.y, 0.f, r * 0.55f, a, m);
		NVGpaint q = nvgRadialGradient(args.vg, c.x, c.y, r * 0.55f, r, m, z);
		nvgBeginPath(args.vg);
		nvgCircle(args.vg, c.x, c.y, r * 0.55f);
		nvgFillPaint(args.vg, p);
		nvgFill(args.vg);
		nvgBeginPath(args.vg);
		nvgRect(args.vg, 0.f, 0.f, box.size.x, box.size.y);
		nvgFillPaint(args.vg, q);
		nvgFill(args.vg);
		nvgResetScissor(args.vg);
	}
};

struct TubeWidget : ModuleWidget {
	TubeWidget(Tube* module) : ModuleWidget() {
		setModule(module);
		setPanel(createKarltronPanel("tube"));

		// micro DotKnobs (the Mixer's), per the headshot: the panel is a
		// tight squeeze - 35 mm tube + three knobs
		addParam(createParamCentered<DotKnob>(mm2px(Vec(22.4f, 62.f)), module, Tube::OFF_IN_PARAM));
		addParam(createParamCentered<DotKnob>(mm2px(Vec(22.4f, 79.f)), module, Tube::OFF_WAVE_PARAM));
		addParam(createParamCentered<DotKnob>(mm2px(Vec(22.4f, 96.f)), module, Tube::OFF_OUT_PARAM));

		// the feed switch: SW1 ON-ON, up = feedback on
		LeverSwitch* feed = createParamCentered<LeverSwitch>(mm2px(Vec(6.2f, 27.5f)), module, Tube::FEED_PARAM);
		addParam(feed);
		feed->positions = 2;
		feed->flip = true;

		// five LEDs under the panel, drawn as wide glow halos lighting the
		// tube instead of a lens dot (Karl), at his corners: amber upper
		// left, out-cv red upper right, in-cv red lower left, wave blue
		// lower right, feed green mid-window. 24 mm boxes anchored at the
		// window corners so the washes overlap across the whole slot
		// (Karl: the 16 mm halos lit only a small patch)
		auto mkGlow = [&](float x, float y, int rgb, int id) {
			TubeGlow* w = createLight<TubeGlow>(mm2px(Vec(x - 12.f, y - 12.f)), module, id);
			w->rgb = rgb;
			w->box.size = mm2px(Vec(24.f, 24.f));
			addChild(w);
		};
		mkGlow(12.6f, 20.5f, 0xffb05c, Tube::LED_AMBER);
		mkGlow(17.9f, 20.5f, 0xff463c, Tube::LED_OUT);
		mkGlow(12.6f, 47.5f, 0xff463c, Tube::LED_IN);
		mkGlow(17.9f, 47.5f, 0x4f8cff, Tube::LED_WAVE);
		mkGlow(15.24f, 34.f, 0x53e07c, Tube::LED_FEED);

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.f, 62.f)), module, Tube::CVIN_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.f, 79.f)), module, Tube::CVWAVE_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.f, 96.f)), module, Tube::CVOUT_INPUT));

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(7.f, 108.f)), module, Tube::IN_INPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(22.4f, 108.f)), module, Tube::OUT_OUTPUT));
		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(9.6f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

	}
};

Model* modelTube = createModel<Tube, TubeWidget>("tube");