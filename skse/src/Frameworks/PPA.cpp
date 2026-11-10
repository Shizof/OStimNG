#include "PPA.h"

#include "Config/Config.h"
#include "Core/ThreadManager.h"
#include "PPA/AccuratePenetrationAPI.h"
#include "Util/StringUtil.h"

namespace Frameworks {
    namespace PPA {
        #pragma region Utility
        AccuratePenetration::API::InteractionAction toPPAAction(PPAAction action) {
            switch (action) {
                case PPAAction::ANUS:
                    return AccuratePenetration::API::InteractionAction::Anus;
                case PPAAction::HAND_L:
                    return AccuratePenetration::API::InteractionAction::HandL;
                case PPAAction::HAND_R:
                    return AccuratePenetration::API::InteractionAction::HandR;
                case PPAAction::HANDS:
                    return AccuratePenetration::API::InteractionAction::Hands;
                case PPAAction::MOUTH:
                    return AccuratePenetration::API::InteractionAction::Mouth;
                case PPAAction::NONE:
                    return AccuratePenetration::API::InteractionAction::None;
                case PPAAction::UNDEFINED:
                    return AccuratePenetration::API::InteractionAction::None;
                case PPAAction::VAGINA:
                    return AccuratePenetration::API::InteractionAction::Vagina;
                default:
                    return AccuratePenetration::API::InteractionAction::None;
            }
        }
        #pragma endregion

        namespace PPAActionAPI {
            PPAAction fromString(std::string action) {
                StringUtil::toLower(&action);

                if (action == "vagina") {
                    return PPAAction::VAGINA;
                } else if (action == "anus") {
                    return PPAAction::ANUS;
                } else if (action == "mouth") {
                    return PPAAction::MOUTH;
                } else if (action == "hands") {
                    return PPAAction::HANDS;
                } else if (action == "handr") {
                    return PPAAction::HAND_R;
                } else if (action == "handl") {
                    return PPAAction::HAND_L;
                } else if (action == "none") {
                    return PPAAction::NONE;
                }

                return PPAAction::UNDEFINED;
            }
        }

        
        AccuratePenetration::API::SetActorInteractionFn setInteraction = nullptr;

        void __cdecl onAnimationUpdate(const AccuratePenetration::API::AnimationUpdateEvent* a_event, void* a_userData) {
            if (!setInteraction || !a_event || a_event->apiVersion != AccuratePenetration::API::kVersion || a_event->size < sizeof(AccuratePenetration::API::AnimationUpdateEvent) || a_event->ending || (a_event->actorCount && !a_event->actors)) {
                return;
            }

            for (std::uint32_t i = 0; i < a_event->actorCount; ++i) {
                RE::Actor* performer = a_event->actors[i].actor.get().get();
                if (!performer) {
                    continue;
                }

                Threading::Thread* thread = Threading::ThreadManager::GetSingleton()->findThread(GameAPI::GameActor(performer));
                if (!thread) {
                    continue;
                }

                Threading::ThreadActor* threadActor = thread->GetActor(GameAPI::GameActor(performer));
                if (!threadActor) {
                    continue;
                }

                Graph::GraphActor* graphActor = threadActor->getGraphActor();
                if (!graphActor) {
                    continue;
                }

                if (graphActor->ppaAction == PPAAction::UNDEFINED) {
                    continue;
                } else if (graphActor->ppaAction == PPAAction::NONE) {
                    setInteraction(a_event->actors[i].actor, AccuratePenetration::API::InteractionAction::None, {});
                } else {
                    Threading::ThreadActor* target = thread->GetActor(graphActor->ppaTarget);
                    if (target && target->getActor().form) {
                        setInteraction(a_event->actors[i].actor, toPPAAction(graphActor->ppaAction), target->getActor().form->GetHandle());
                    }
                }
            }
        }

        void setUp() {
            if (!Config::Config::autoPPA) {
                return;
            }

            constexpr auto dllPath = "Data/SKSE/Plugins/AccuratePenetration.dll";
            if (!std::filesystem::exists(dllPath)) {
                logger::info("PPA is not installed");
                return;
            }

            logger::info("setting up PPA");

            const HMODULE ppa = GetModuleHandleW(AccuratePenetration::API::kPluginDLL);
            if (!ppa) {
                logger::info("PPA module not found");
                return;
            }

            using GetAPIFn = const AccuratePenetration::API::InterfaceV1*(__cdecl*)();
            const auto getAPI = reinterpret_cast<GetAPIFn>(GetProcAddress(ppa, AccuratePenetration::API::kGetAPIFunctionNameV1));
            if (!getAPI) {
                logger::info("PPA getAPI function not found");
                return;
            }

            const auto* api = getAPI();
            if (!api || api->version != AccuratePenetration::API::kVersion || api->size < sizeof(AccuratePenetration::API::InterfaceV1) || !api->RegisterAnimationUpdateListener || !api->UnregisterAnimationUpdateListener) {
                logger::warn("PPA listener API missing or incompatible");
                return;
            }
			
            setInteraction = reinterpret_cast<AccuratePenetration::API::SetActorInteractionFn>(GetProcAddress(ppa, AccuratePenetration::API::kSetActorInteractionFunctionName));
            if (!setInteraction) {
                logger::warn("PPA SetActorInteraction export not found; OStim target overrides disabled (PPA automatic tracking remains available)");
                return;
            }

            const auto listener = api->RegisterAnimationUpdateListener(onAnimationUpdate, nullptr);
            if (!listener) {
                setInteraction = nullptr;
                logger::warn("PPA listener registration failed");
                return;
            }

            logger::info("PPA integration was set up");
        }
    }
}
