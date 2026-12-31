// Lemmings PS5 - factory of the single game design.
#pragma once
#include "app/concept.hpp"
#include <memory>
namespace hui::concepts
{
std::unique_ptr<app::Concept> make_lemmings(app::Context &context);
bool lemmings_quit_requested();
} // namespace hui::concepts
