#include "Config.h"
#include "Sim.h"
int main( int argc, char **argv )
{
    using namespace evergreen;
    const LaunchS launch = parseCommandLine( argc, argv );
    if ( !launch.m_settingsDir.empty() ) setSettingsDir( launch.m_settingsDir );
    return runSimulation( launch.m_check, launch.m_suite, launch.m_seed );
}
