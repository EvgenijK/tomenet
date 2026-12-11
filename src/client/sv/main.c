/* Transitional CLI entry: the existing synthetic/check launcher lives with
 * its diagnostic harness until the production CLI is separated. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "diagnostics/launcher.h"
#include "ui/cursor-gallery.h"
#include "ui/kit-gallery.h"

int main(int argc, char **argv)
{
    if(argc>1 && !SDL_strcmp(argv[1],"--cursor-preview"))
        return sv_cursor_gallery_main(argc-1,argv+1);
    if (argc > 1 && !SDL_strcmp(argv[1], "--ui-kit"))
        return sv_ui_kit_gallery_main(argc - 1, argv + 1);
    return sv_diagnostics_main(argc, argv);
}
