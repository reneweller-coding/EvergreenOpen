/**
 * @file Sim_Story.h
 * @brief The checks of the rivals' stories (Story.h), a part of the suite `crowd` (Sim_Crowd.cpp).
 * @author Rene Weller
 */
#pragma once

#include "Sim.h"

namespace evergreen
{

/**
 * @brief The texts are complete and drawable in both languages; no step is ever skipped or told twice; the greetings and the
 *        lines after the round fit what was played.
 * @param[in,out] log  the results
 */
void storySuite( SimLog &log );

}   // namespace evergreen
