// Lemmings PS5 - the game is the only design of the application.
#include "concepts/concepts.hpp"
namespace hui::app
{
std::span<const ConceptFactory> concept_registry()
{
    static constexpr ConceptFactory kFactories[] = {
        concepts::make_lemmings,
    };
    return kFactories;
}
}
