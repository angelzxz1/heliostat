#include "../core/RackProcessor.h"
#include "solstice/Solstice.h"
#include "zenith/Zenith.h"
#include "horizon/Horizon.h"
#include "corona/Corona.h"
#include "twilight/Twilight.h"
#include "eclipse/Eclipse.h"
#include "flare/Flare.h"
#include "meridian/Meridian.h"
#include "aurora/Aurora.h"
#include "halo/Halo.h"
#include "lumen/Lumen.h"
#include "dusk/Dusk.h"
#include "nebula/Nebula.h"
#include "ember/Ember.h"
#include "comet/Comet.h"
#include "parallax/Parallax.h"
#include "orbit/Orbit.h"
#include "nova/Nova.h"
#include "gemini/Gemini.h"
#include "vulcan/Vulcan.h"
#include "umbra/Umbra.h"
#include "nimbus/Nimbus.h"
#include "lyra/Lyra.h"
#include "vega/Vega.h"
#include "quasar/Quasar.h"
#include "sirius/Sirius.h"
#include "pulsar/Pulsar.h"

namespace rs
{
std::unique_ptr<RackProcessor> createRack (RackType t)
{
    switch (t)
    {
        case RackType::solstice: return std::make_unique<SolsticeProcessor>();
        case RackType::zenith:   return std::make_unique<ZenithProcessor>();
        case RackType::horizon:  return std::make_unique<HorizonProcessor>();
        case RackType::corona:   return std::make_unique<CoronaProcessor>();
        case RackType::twilight: return std::make_unique<TwilightProcessor>();
        case RackType::eclipse:  return std::make_unique<EclipseProcessor>();
        case RackType::flare:    return std::make_unique<FlareProcessor>();
        case RackType::meridian: return std::make_unique<MeridianProcessor>();
        case RackType::aurora:   return std::make_unique<AuroraProcessor>();
        case RackType::halo:     return std::make_unique<HaloProcessor>();
        case RackType::lumen:    return std::make_unique<LumenProcessor>();
        case RackType::dusk:     return std::make_unique<DuskProcessor>();
        case RackType::nebula:   return std::make_unique<NebulaProcessor>();
        case RackType::ember:    return std::make_unique<EmberProcessor>();
        case RackType::comet:    return std::make_unique<CometProcessor>();
        case RackType::parallax: return std::make_unique<ParallaxProcessor>();
        case RackType::orbit:    return std::make_unique<OrbitProcessor>();
        case RackType::nova:      return std::make_unique<NovaProcessor>();
        case RackType::gemini:    return std::make_unique<GeminiProcessor>();
        case RackType::vulcan:    return std::make_unique<VulcanProcessor>();
        case RackType::umbra:     return std::make_unique<UmbraProcessor>();
        case RackType::nimbus:    return std::make_unique<NimbusProcessor>();
        case RackType::lyra:      return std::make_unique<LyraProcessor>();
        case RackType::vega:      return std::make_unique<VegaProcessor>();
        case RackType::quasar:    return std::make_unique<QuasarProcessor>();
        case RackType::sirius:    return std::make_unique<SiriusProcessor>();
        case RackType::pulsar:   return std::make_unique<PulsarProcessor>();
        default: break;
    }
    return nullptr;
}
} // namespace rs
