// Entrada de cada plugin suelto: el mismo procesador de Heliostat con un unico equipo (RS_UNIT, ver cmake/Units.cmake).
#include "../host/PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new rs::RackSuiteProcessor (rs::RackType::RS_UNIT); }
