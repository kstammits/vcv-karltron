// karltron spVCF — Steiner-Parker VCF, 8HP (karltron.com/spvcf)
// Hardware: diode-latter Steiner core around an SSI2164 (four VCAs). One set
// of outputs, three injection inputs (Lo/Med/Hi lanes), a passive Lo/Med/Hi
// tap row, v/oct + FM + Res CVs, cutoff/FM/Res/Drive knobs, and a face
// trimpot for the v/oct tracking cal. "Resonance goes back into the
// bandpass lane", so it self-resonates Steiner-style.
// Panel per the hardware photo (spVCF-front.jpeg).
// Digital render: three matched state-variable cores share the cutoff,
// resonance and drive -- one per input jack -- so each jack's signal comes
// out of Med as its own filter type (Low in = lowpass, Med in = bandpass,
// High in = highpass), the way the hardware's single output serves all
// three injection inputs. The Lo/Hi jacks are two-pole lowpass/highpass
// taps of that Med path, corner at the cutoff knob (hardware: three 4K7
// output networks, R30/R31/R35 in the BOM).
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

	float bp1 = 0.f, lp1 = 0.f, bp2 = 0.f, lp2 = 0.f, bp3 = 0.f, lp3 = 0.f;
	float loA = 0.f, loB = 0.f;

	SpVcf() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN);
		configParam<TrimQuantity>(CUTOFF_PARAM, 0.f, 1.f, 0.5f, "Cutoff (exponential; V/oct tracked by the trimpot)");
		configParam(FM_PARAM, -1.f, 1.f, 0.2f, "FM attenuverter for the FM jack (bipolar)");
		configParam(RES_PARAM, 0.f, 1.f, 0.f, "Resonance (back into the bandpass lane; self-oscillates at the top)");
		configParam(DRIVE_PARAM, 0.f, 1.f, 0.5f, "Drive (the input VCAs into the three lanes)");
		configParam<TrimQuantity>(TRIM_PARAM, 0.9f, 1.1f, 1.0f, "V/oct tracking cal trim");
		configInput(IN_LO_INPUT, "Low in (lowpass mode)");
		configInput(IN_MED_INPUT, "Med in (bandpass mode)");
		configInput(IN_HI_INPUT, "High in (highpass mode)");
		configInput(VO_INPUT, "V/oct");
		configInput(FM_INPUT, "FM (through the attenuverter)");
		configInput(RES_INPUT, "Resonance CV");
		configOutput(LO_OUTPUT, "Low out (simple lowpass of Med, corner at cutoff)");
		configOutput(MED_OUTPUT, "Med out (clean audio path; Low in = lowpass, Med in = bandpass, High in = highpass)");
		configOutput(HI_OUTPUT, "High out (simple highpass of Med, corner at cutoff)");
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
		// resonance knob up = more resonance: q is the damping term in the
		// HP summer, so map it (1-res)^2 (res=1 -> q=0 -> self-oscillates at
		// the top); the Res CV jack reduces damping (positive = more res)
		float q = (1.f - params[RES_PARAM].getValue()) * (1.f - params[RES_PARAM].getValue()) * 3.5f
			- std::min(std::max(inputs[RES_INPUT].getVoltage(), -2.f), 2.f) * 0.5f;
		q = std::min(std::max(q, 0.f), 4.f);
		// drive runs the three input VCAs like the hardware's SSI2164s:
		// exponential in the knob (dB-linear control), fully closed at 0 so
		// the input disappears, up to 2x at the top for the "drive" push
		float u = params[DRIVE_PARAM].getValue();
		float d = 2.f * (std::exp(u) - 1.f) / (std::exp(1.f) - 1.f);
		float inLo = inputs[IN_LO_INPUT].getVoltage() * d;
		float inMed = inputs[IN_MED_INPUT].getVoltage() * d;
		float inHi = inputs[IN_HI_INPUT].getVoltage() * d;

		// Three matched cores, one per input jack, so each jack's signal
		// comes out of Med as its own filter type (karltron.com/spvcf:
		// "one output for three inputs"). Resonance feeds back into each
		// core's bandpass lane, Steiner-style; self-oscillates at the top.
		// (The old single-core lane sum was hp + bp + lp, which for a Low
		// in reduced to (1-q)*bp -- a full null at q=1, mid-res-knob.)
		float hp1 = inLo - lp1 - q * bp1;
		bp1 += g * hp1;
		lp1 += g * bp1;
		bp1 = std::min(std::max(bp1, -10.f), 10.f);
		lp1 = std::min(std::max(lp1, -10.f), 10.f);

		float hp2 = inMed - lp2 - q * bp2;
		bp2 += g * hp2;
		lp2 += g * bp2;
		bp2 = std::min(std::max(bp2, -10.f), 10.f);
		lp2 = std::min(std::max(lp2, -10.f), 10.f);

		float hp3 = inHi - lp3 - q * bp3;
		bp3 += g * hp3;
		lp3 += g * bp3;
		bp3 = std::min(std::max(bp3, -10.f), 10.f);
		lp3 = std::min(std::max(lp3, -10.f), 10.f);

		// Med = the clean audio path: the matched lane of each jack summed
		// (lp of Low in, bp of Med in, hp of High in), soft-clipped at
		// unity gain so it stays clean until the drive knob pushes it
		float med = std::tanh((lp1 + bp2 + hp3) / 4.5f) * 4.5f;
		outputs[MED_OUTPUT].setVoltage(med);
		// Lo/Hi are simple two-pole filters of Med, corner at the cutoff
		// knob: Lo keeps the low end, Hi keeps the high end, 12 dB/oct.
		// Hi uses the exact 2-pole highpass (med - 2*stage1 + stage2);
		// subtracting only the lowpass would leak ~-6 dB below the corner
		// because of the phase shift
		float a = 1.f - std::exp(-2.f * M_PI * fc / sr);
		loA += a * (med - loA);
		loB += a * (loA - loB);
		outputs[LO_OUTPUT].setVoltage(loB);
		outputs[HI_OUTPUT].setVoltage(med - 2.f * loA + loB);
	}
};

struct SpVcfWidget : ModuleWidget {
	SpVcfWidget(SpVcf* module) : ModuleWidget() {
		setModule(module);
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
		sn->box.pos = mm2px(Vec(11.02f, 117.3f));
		sn->box.size = mm2px(Vec(18.6f, 10.2f));
		addChild(sn);

	}
};

Model* modelSpvcf = createModel<SpVcf, SpVcfWidget>("spvcf");