#include "plugin.hpp"


Plugin* pluginInstance;


void init(Plugin* p) {
	pluginInstance = p;

	// Add modules here
	// p->addModel(modelMyModule);
	// p->addModel(modelModule1);
	p->addModel(modelMult);
	p->addModel(modelUvco);
	p->addModel(modelAdar);
	p->addModel(modelMixer);
	p->addModel(modelDualDelay);
	p->addModel(modelTM2);

	// Any other plugin initialization may go here.
	// As an alternative, consider lazy-loading assets and lookup tables when your module is created to reduce startup times of Rack.
}
