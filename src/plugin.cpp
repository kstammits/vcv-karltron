#include "plugin.hpp"


Plugin* pluginInstance;


void init(Plugin* p) {
	pluginInstance = p;

	// Add modules here
	// p->addModel(modelMyModule);
	p->addModel(modelMult);
	p->addModel(modelUvco);
	p->addModel(modelAdar);
	p->addModel(modelMixer);
	p->addModel(modelDualDelay);
	p->addModel(modelTM2);
	p->addModel(modelSaws);
	p->addModel(modelXorbell);
	p->addModel(modelPerk);
	p->addModel(modelSpvcf);
	p->addModel(modelShady);
	p->addModel(modelCrimps);
	p->addModel(modelVca);
	p->addModel(modelCmp);
	p->addModel(modelNoise);
	p->addModel(modelClock);
	p->addModel(modelTube);
	p->addModel(modelDccf);

	// Any other plugin initialization may go here.
	// As an alternative, consider lazy-loading assets and lookup tables when your module is created to reduce startup times of Rack.
}
