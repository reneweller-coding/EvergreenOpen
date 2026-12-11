/**
 * @file Sim_Touch.cpp
 * @brief The touch suite: the controls' size and place on several screens, and what fingers do to the input (see Touch.h).
 * @author Rene Weller
 */
#include "Sim.h"
#include "Touch.h"

#include <cmath>

namespace evergreen
{

namespace
{

/** @return a finger at the centre of a control */
PointerS on( const TouchControlS &c, int id = 1 )
{
    return { id, c.m_centre };
}

/** @brief The suite. */
void touchSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    struct ScreenS { float w, h, dpi; const char *name; };
    const ScreenS screens[] = { { 1280, 720, 269, "1280x720 (desktop test)" }, { 2400, 1080, 420, "phone 2400x1080" },
                                { 1920, 1200, 240, "tablet 1920x1200" }, { 1600, 720, 300, "tall phone 1600x720" } };
    const Vector4 notch = { 90.0f, 0.0f, 0.0f, 20.0f };
    for ( const ScreenS &s : screens )
    {
        const float mm = s.dpi / 25.4f;
        bool        big = true, inside = true, apart = true;
        for ( TouchModeE mode : { TouchModeE::AIM, TouchModeE::SWING, TouchModeE::MENU } )
            for ( bool putt : { false, true } )
            {
                const auto list = Touch::layout( mode, putt, s.w, s.h, s.dpi, notch );
                for ( size_t i = 0; i < list.size(); ++i )
                {
                    const TouchControlS &c = list[i];
                    big = big && c.m_radius * 2.0f >= 9.0f * mm - 0.01f;
                    inside = inside && c.m_centre.x - c.m_radius >= notch.x && c.m_centre.x + c.m_radius <= s.w &&
                             c.m_centre.y - c.m_radius >= 0.0f && c.m_centre.y + c.m_radius <= s.h - notch.w;
                    for ( size_t j = i + 1; j < list.size(); ++j )
                    {
                        const bool ok = std::hypot( c.m_centre.x - list[j].m_centre.x, c.m_centre.y - list[j].m_centre.y ) >= c.m_radius + list[j].m_radius;
                        if ( !ok ) log.info( "overlap: control %d and %d (mode %d, putt %d)", static_cast<int>( c.m_id ), static_cast<int>( list[j].m_id ), static_cast<int>( mode ), putt ? 1 : 0 );
                        apart = apart && ok;
                    }
                }
            }
        log.check( big, "%s: every control is at least 9 mm across", s.name );
        log.check( inside, "%s: every control is inside the safe area", s.name );
        log.check( apart, "%s: no two controls overlap", s.name );
    }

    // What fingers do.
    const float W = 1280, H = 720, dpi = 269;
    const Vector4 safe = { 0, 0, 0, 0 };
    Touch         t;
    t.init( true );
    TouchViewS aim;
    aim.m_mode = TouchModeE::AIM;
    InputS      in;
    t.process( in, 1.0f / 60.0f, aim, {}, W, H, dpi, safe );
    const auto list = t.controls();
    const TouchControlS *swing = nullptr, *longer = nullptr, *shorter = nullptr, *type = nullptr, *power = nullptr, *spin = nullptr, *pause = nullptr;
    for ( const TouchControlS &c : list )
    {
        if ( c.m_id == ControlE::SWING ) swing = &c;
        if ( c.m_id == ControlE::CLUB_LONGER ) longer = &c;
        if ( c.m_id == ControlE::CLUB_SHORTER ) shorter = &c;
        if ( c.m_id == ControlE::SHOT_TYPE ) type = &c;
        if ( c.m_id == ControlE::POWER ) power = &c;
        if ( c.m_id == ControlE::SPIN ) spin = &c;
        if ( c.m_id == ControlE::PAUSE ) pause = &c;
    }
    log.check( swing && longer && shorter && type && power && spin && pause, "aiming shows swing, club +/-, shot type, power, spin and pause" );
    if ( !( swing && longer && shorter && type && power && spin && pause ) ) return;

    auto frame = [&]( const std::vector<PointerS> &f, const TouchViewS &v, float dt = 1.0f / 60.0f )
    {
        InputS i;
        t.process( i, dt, v, f, W, H, dpi, safe );
        return i;
    };
    InputS a = frame( { on( *swing ) }, aim );
    InputS b = frame( { on( *swing ) }, aim );
    InputS c = frame( {}, aim );
    log.check( a.pressed( ActionE::SWING ) && !b.pressed( ActionE::SWING ) && b.down( ActionE::SWING ) && !c.down( ActionE::SWING ),
               "a finger on the swing button: pressed once, held, released" );
    log.check( frame( { on( *longer ) }, aim ).pressed( ActionE::CLUB_UP ) && ( frame( {}, aim ), true ), "club + is CLUB_UP" );
    log.check( frame( { on( *shorter ) }, aim ).pressed( ActionE::CLUB_DOWN ) && ( frame( {}, aim ), true ), "club - is CLUB_DOWN" );
    log.check( frame( { on( *type ) }, aim ).pressed( ActionE::SHOT_TYPE ) && ( frame( {}, aim ), true ), "the shot type button" );
    log.check( frame( { on( *power ) }, aim ).pressed( ActionE::POWER_SHOT ) && ( frame( {}, aim ), true ), "the power shot button" );
    log.check( frame( { on( *pause ) }, aim ).pressed( ActionE::PAUSE ) && ( frame( {}, aim ), true ), "the pause button" );

    // A club held down steps again after a pause.
    {
        int steps = 0;
        for ( int i = 0; i < 90; ++i ) steps += frame( { on( *longer ) }, aim ).pressed( ActionE::CLUB_UP ) ? 1 : 0;
        frame( {}, aim );
        log.check( steps >= 6 && steps <= 12, "a held club button repeats (%d steps in 1.5 s)", steps );
    }

    // Aiming: a drag on the scene to the right asks the game for a turn to the right; the same distance turns it the same angle.
    {
        float turned = 0.0f;   // what Game::updateAim() would do: aim -= m_aim * rate * dt
        Vector2 p = { 640, 150 };
        frame( { { 7, p } }, aim );
        for ( int i = 0; i < 30; ++i )
        {
            p.x += 6.0f;
            turned -= frame( { { 7, p } }, aim ).m_aim * 0.45f / 60.0f;
        }
        frame( {}, aim );
        const float expected = -( 30 * 6.0f / W ) * 0.7f;
        log.check( std::fabs( turned - expected ) < 0.01f && turned < 0.0f, "dragging right %.0f px turns the aim %.3f rad to the right", 180.0f, -turned );
        TouchViewS putt = aim;
        putt.m_putt = true;
        float turnedP = 0.0f;
        p = { 640, 150 };
        frame( { { 7, p } }, putt );
        for ( int i = 0; i < 30; ++i )
        {
            p.x += 6.0f;
            turnedP -= frame( { { 7, p } }, putt ).m_aim * 0.22f / 60.0f;
        }
        frame( {}, putt );
        log.check( std::fabs( turnedP ) < std::fabs( turned ) * 0.6f, "putting aims finer (%.3f rad against %.3f)", -turnedP, -turned );
    }
    // A finger that began on a button does not aim.
    {
        Vector2 p = swing->m_centre;
        frame( { { 3, p } }, aim );
        p.x -= 40.0f;
        const InputS i = frame( { { 3, p } }, aim );
        frame( {}, aim );
        log.check( i.m_aim == 0.0f, "a finger on a button does not aim" );
    }
    // The spin pad: the game moves the impact by input * 1.6 * dt; one frame lands on the finger.
    {
        TouchViewS v = aim;
        v.m_impact = { 0.0f, 0.0f };
        const Vector2 target = { spin->m_centre.x + spin->m_radius * 0.5f, spin->m_centre.y - spin->m_radius * 0.25f };
        const InputS  i = frame( { { 4, target } }, v );
        const float   dt = 1.0f / 60.0f;
        const Vector2 landed = { i.m_impact.x * 1.6f * dt, i.m_impact.y * 1.6f * dt };
        log.check( std::fabs( landed.x - 0.5f ) < 0.01f && std::fabs( landed.y - 0.25f ) < 0.01f, "the spin pad takes the impact point to the finger (%.2f, %.2f)", landed.x, landed.y );
        frame( {}, aim );
    }
    // Putting has no type, power or spin.
    {
        TouchViewS putt = aim;
        putt.m_putt = true;
        frame( {}, putt );
        bool none = true;
        for ( const TouchControlS &k : t.controls() ) none = none && k.m_id != ControlE::SHOT_TYPE && k.m_id != ControlE::POWER && k.m_id != ControlE::SPIN;
        log.check( none && !t.controls().empty(), "putting hides shot type, power and spin" );
    }
    // The meter: a tap anywhere is the click, at once.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::SWING;
        const InputS i = frame( { { 5, { 300, 200 } } }, v );
        frame( {}, v );
        log.check( i.pressed( ActionE::SWING ), "a tap anywhere clicks the meter" );
    }
    // Waiting screens: a tap is "go on", a held finger is "skip".
    {
        TouchViewS v;
        v.m_mode = TouchModeE::TAP;
        const InputS i = frame( { { 6, { 300, 200 } } }, v );
        const InputS h = frame( { { 6, { 300, 200 } } }, v );
        frame( {}, v );
        log.check( i.pressed( ActionE::SWING ) && h.down( ActionE::SKIP ) && !h.pressed( ActionE::SWING ), "a tap goes on, a held finger skips" );
    }
    // Menus: d-pad, OK, back, with repeat.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::MENU;
        frame( {}, v );
        const TouchControlS *up = nullptr, *ok = nullptr, *back = nullptr, *right = nullptr;
        for ( const TouchControlS &k : t.controls() )
        {
            if ( k.m_id == ControlE::UP ) up = &k;
            if ( k.m_id == ControlE::OK ) ok = &k;
            if ( k.m_id == ControlE::BACK ) back = &k;
            if ( k.m_id == ControlE::RIGHT ) right = &k;
        }
        log.check( up && ok && back && right, "menus show d-pad, OK and back" );
        if ( up && ok && back && right )
        {
            log.check( frame( { on( *up ) }, v ).pressed( ActionE::CLUB_UP ), "menu up" );
            frame( {}, v );
            log.check( frame( { on( *right ) }, v ).pressed( ActionE::AIM_RIGHT ), "menu right" );
            frame( {}, v );
            log.check( frame( { on( *ok ) }, v ).pressed( ActionE::SWING ), "menu OK" );
            frame( {}, v );
            log.check( frame( { on( *back ) }, v ).pressed( ActionE::BACK ), "menu back" );
            frame( {}, v );
        }
    }
    // Off: nothing.
    {
        TouchViewS v;
        v.m_mode = TouchModeE::OFF;
        const InputS i = frame( { { 8, { 300, 200 } } }, v );
        log.check( !i.pressed( ActionE::SWING ) && t.controls().empty(), "the computer's play has no touch controls" );
    }
}

const SimSuiteRegistrarS g_touch( "touch", &touchSuite );

}   // namespace

}   // namespace evergreen
