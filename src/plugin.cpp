#include "plugin.hpp"

Plugin* pluginInstance;

void init(Plugin* p) {
	pluginInstance = p;
	p->addModel(modelHydra);
	p->addModel(modelScenes);
	p->addModel(modelEditor);
}
