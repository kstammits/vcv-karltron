#pragma once
#include <rack.hpp>


using namespace rack;

// Declare the Plugin, defined in plugin.cpp
extern Plugin* pluginInstance;

// Karltron panels ship as a light/dark pair: the dark variant is a
// graphite-gray face with white silkscreen (the JLCPCB black hardware),
// baked by panels/mkpanel.py. ThemedSvgPanel swaps them live on Rack's
// dark-panels setting, so one call covers both themes.
inline app::ThemedSvgPanel* createKarltronPanel(const std::string& mod) {
	return createPanel<app::ThemedSvgPanel>(
		asset::plugin(pluginInstance, "res/" + mod + ".svg"),
		asset::plugin(pluginInstance, "res/" + mod + "_dark.svg"));
}

// Declare each Model, defined in each module source file
// extern Model* modelMyModule;
extern Model* modelMult;
extern Model* modelUvco;
extern Model* modelAdar;
extern Model* modelMixer;
extern Model* modelDualDelay;
extern Model* modelTM2;
extern Model* modelSaws;
extern Model* modelXorbell;
extern Model* modelPerk;
extern Model* modelSpvcf;
extern Model* modelShady;
extern Model* modelCrimps;
extern Model* modelVca;
extern Model* modelCmp;
extern Model* modelNoise;
extern Model* modelClock;
extern Model* modelTube;
extern Model* modelDccf;
