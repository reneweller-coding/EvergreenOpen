/**
 * @file CritterRigs.h
 * @brief The states and rig nodes of the critter kinds that another layer drives besides the critter layer itself: the
 *        little joys (MiniEvents.cpp) cast a squirrel, sparrows, a duck, a mole, a fish, a gull, a marmot and a
 *        butterfly and steer them through these numbers. The kinds' files (Critter_Birds/Ground/Small/Wild.cpp) use
 *        the same enums, so a change of a kind's states or node order is seen by both (and the compiler, not a copy,
 *        keeps them in step). The quadrupeds' nodes are in CritterQuad.h (QuadNodeE).
 *
 * Append, never reorder: the numbers are CritterS::m_state and the rig's node indices.
 *
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/** @brief The nodes of every bird (Critter_Birds.cpp's builders lay them out in this order). */
enum BirdNodeE : int { B_BODY = 0, B_N1, B_N2, B_HEAD, B_TAIL, B_WINGL, B_WINGR, B_LEGL, B_LEGR, B_SHINL, B_SHINR, B_EYEL, B_EYER, B_X1 };

/** @brief The sparrow's states. */
enum SparrowStateE : int { SP_GROUND = 0, SP_FLY, SP_GONE, SP_RETURN, SP_PERCH };

/** @brief The (wild) duck's and swan's states; the companion duck is Critter_Caddie.cpp's own. */
enum DuckStateE : int { DK_IDLE = 0, DK_SWIM, DK_DABBLE, DK_FLAP, DK_FLEE };

/** @brief The gull's states. */
enum GullStateE : int { GL_SAIL = 0, GL_STAND, GL_WALK, GL_UP, GL_LAND };

/** @brief The squirrel's states. */
enum SquirrelStateE : int { SQ_SIT = 0, SQ_HOP, SQ_DASH, SQ_CLIMB, SQ_HIDE, SQ_DESCEND };

/** @brief The mole's nodes and states. */
enum MoleNodeE : int { MO_BODY = 0, MO_HEAD, MO_HANDL, MO_HANDR, MO_EYEL, MO_EYER };
enum MoleStateE : int { ML_HIDE = 0, ML_PEEK, ML_UP, ML_CLAP, ML_SAD };

/** @brief The fish's nodes and states. */
enum FishNodeE : int { FS_BODY = 0, FS_TAIL, FS_EYEL, FS_EYER };
enum FishStateE : int { FI_WAIT = 0, FI_LEAD, FI_JUMP };

/** @brief The butterfly's and dragonfly's states. */
enum WingedStateE : int { WS_FLUTTER = 0, WS_LANDED };

/** @brief The marmot's states. */
enum MarmotStateE : int { MM_WATCH = 0, MM_WHISTLE, MM_DOWN, MM_PEEK };

}   // namespace evergreen
