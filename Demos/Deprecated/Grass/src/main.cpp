/** ****************************************************************************
  Aurora Grass Demo entry point.
**************************************************************************** */
#include "GrassApp.h"
#include "Aurora/Log.h"

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;

    Aurora::GrassApp app;
    if (!app.setup())
    {
        Aurora::Log::error("Failed to setup application.");
        return 1;
    }

    app.run();
    app.release();
    return 0;
}
