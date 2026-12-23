// karltron spVCF — Steiner-Parker VCF, 8HP (karltron.com/spvcf)
// Hardware: diode-latter Steiner core around an SSI2164 (four VCAs). One set
// of outputs, three injection inputs (Lo/Med/Hi lanes), a passive Lo/Med/Hi
// tap row, v/oct + FM + Res CVs, cutoff/FM/Res/Drive knobs, and a face
// trimpot for the v/oct tracking cal. "Resonance goes back into the
// bandpass lane", so it self-resonates Steiner-style.
// Panel per the hardware photo (spVCF-front.jpeg).
// Digital render: trapezoid state-variable core; each input jack injects at
// its own integrator stage; drive = the input VCAs; taps get a makeup for
// the integrator rolloff.
#include "plugin.hpp"
#include "knob.hpp"
#include "snail.hpp"
#include <cmath>
#include <algorithm>

struct SpVcf : Module {
	enum ParamId {
		CUTOFF_PARAM, FM_PARAM, RES_PARAM, DRIVE_PARAM, TRIM_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		IN_LO_INPUT, IN_MED_INPUT, IN_HI_INPUT, VO_INPUT, FM_INPUT, RES_INPUT,
		INPUTS_LEN
	};
	enum OutputId { LO_OUTPUT, MED_OUTPUT, HI_OUTPUT, OUTPUTS_LEN };

	float bp = 0.f, lp = 0.f;

	SpVcf() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN);
		configParam<TrimQuantity>(CUTOFF_PARAM, 0.f, 1.f, 0.5f, "Cutoff (exponential; V/oct tracked by the trimpot)");
		configParam(FM_PARAM, -1.f, 1.f, 0.f, "FM attenuverter for the FM jack (bipolar)");
		configParam(RES_PARAM, 0.f, 1.f, 0.f, "Resonance (back into the bandpass lane; self-oscillates at the top)");
		configParam(DRIVE_PARAM, 0.f, 1.f, 0.5f, "Drive (the input VCAs into the three lanes)");
		configParam<TrimQuantity>(TRIM_PARAM, 0.9f, 1.1f, 1.0f, "V/oct tracking cal trim");
		configInput(IN_LO_INPUT, "Low in (inject at the lowpass stage)");
		configInput(IN_MED_INPUT, "Med in (inject at the bandpass stage)");
		configInput(IN_HI_INPUT, "High in (inject at the highpass stage)");
		configInput(VO_INPUT, "V/oct");
		configInput(FM_INPUT, "FM (through the attenuverter)");
		configInput(RES_INPUT, "Resonance CV");
		configOutput(LO_OUTPUT, "Low out (lowpass tap)");
		configOutput(MED_OUTPUT, "Med out (bandpass tap)");
		configOutput(HI_OUTPUT, "High out (highpass tap)");
	}

	// exponential cutoff law: 25 Hz CCW -> 6.4 kHz CW
	static float cutoffHz(float p) {
		return 25.f * std::pow(256.f, p);
	}

	void process(const ProcessArgs& args) override {
		float sr = args.sampleRate;
		float fm = inputs[FM_INPUT].getVoltage() * params[FM_PARAM].getValue();
		float vo = inputs[VO_INPUT].getVoltage();
		float fc = cutoffHz(params[CUTOFF_PARAM].getValue())
			* std::pow(2.f, vo + fm + (params[TRIM_PARAM].getValue() - 1.f) * 2.f);
		fc = std::min(std::max(fc, 5.f), sr * 0.45f);
		float g = std::tan(M_PI * fc / sr);
		float q = params[RES_PARAM].getValue() * params[RES_PARAM].getValue() * 3.5f
			+ std::min(std::max(inputs[RES_INPUT].getVoltage(), -2.f), 2.f) * 0.5f;
		q = std::min(std::max(q, 0.f), 4.f);
		float d = 0.1f + params[DRIVE_PARAM].getValue() * 2.9f;
		float inLo = inputs[IN_LO_INPUT].getVoltage() * d;
		float inMed = inputs[IN_MED_INPUT].getVoltage() * d;
		float inHi = inputs[IN_HI_INPUT].getVoltage() * d;

		// Steiner: resonance feeds back into the bandpass lane; each input
		// jack injects at its own integrator stage.
		float hp = inHi - lp - q * bp;
		bp += g * (hp + inMed);
		lp += g * (bp + inLo);
		bp = std::min(std::max(bp, -10.f), 10.f);
		lp = std::min(std::max(lp, -10.f), 10.f);

		// passive taps with makeup for the integrator rolloff
		outputs[LO_OUTPUT].setVoltage(std::tanh(lp * 2.f) * 4.5f);
		outputs[MED_OUTPUT].setVoltage(std::tanh(bp * 2.f) * 4.5f);
		outputs[HI_OUTPUT].setVoltage(std::tanh(hp * 2.f) * 4.5f);
	}
};

struct SpVcfWidget : ModuleWidget {
	SpVcfWidget(SpVcf* module) : ModuleWidget(module) {
		setPanel(createPanel(asset::plugin(pluginInstance, "res/spvcf.svg")));

		// positions measured from mg_spvcf.jpg; KarlKnob colors per the
		// photo markers: green cutoff, white FM, pink res, orange drive
		KarlKnob* cutoff = createParamCentered<KarlKnob>(mm2px(Vec(27.4f, 21.5f)), module, SpVcf::CUTOFF_PARAM);
		addParam(cutoff);
		cutoff->setCol(KCOL_GREEN);
		KarlKnob* fm = createParamCentered<KarlKnob>(mm2px(Vec(12.f, 34.2f)), module, SpVcf::FM_PARAM);
		addParam(fm);
		fm->setCol(KCOL_WHITE);
		KarlKnob* reso = createParamCentered<KarlKnob>(mm2px(Vec(27.3f, 47.7f)), module, SpVcf::RES_PARAM);
		addParam(reso);
		reso->setCol(KCOL_PINK);
		KarlKnob* drive = createParamCentered<KarlKnob>(mm2px(Vec(11.8f, 60.1f)), module, SpVcf::DRIVE_PARAM);
		addParam(drive);
		drive->setCol(KCOL_ORANGE);
		addParam(createParamCentered<GoldTrimpot>(mm2px(Vec(27.8f, 36.3f)), module, SpVcf::TRIM_PARAM));

		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.f, 80.2f)), module, SpVcf::VO_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.1f, 80.2f)), module, SpVcf::FM_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(31.4f, 80.2f)), module, SpVcf::RES_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(9.1f, 95.f)), module, SpVcf::IN_LO_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(20.2f, 95.f)), module, SpVcf::IN_MED_INPUT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(31.3f, 95.3f)), module, SpVcf::IN_HI_INPUT));

		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(9.f, 109.9f)), module, SpVcf::LO_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(20.1f, 109.9f)), module, SpVcf::MED_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(31.3f, 110.f)), module, SpVcf::HI_OUTPUT));

		SnailWidget* sn = new SnailWidget();
		sn->box.pos = mm2px(Vec(11.f, 117.5f));
		sn->box.size = mm2px(Vec(18.f, 10.f));
		addChild(sn);
	}
};

Model* modelSpvcf = createModel<SpVcf, SpVcfWidget>("spvcf");