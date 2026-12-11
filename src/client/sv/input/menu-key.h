#ifndef SV_MENU_KEY_H
#define SV_MENU_KEY_H
#include <SDL3/SDL.h>
/* Apply only while a selectable menu/list owns navigation. Numeric/text
 * fields and gameplay keep the original physical gesture. */
static inline SDL_Keycode sv_menu_key(SDL_Keycode key)
{
    switch(key){
    case SDLK_KP_4:return SDLK_LEFT;
    case SDLK_KP_8:return SDLK_UP;
    case SDLK_KP_6:return SDLK_RIGHT;
    case SDLK_KP_2:return SDLK_DOWN;
    default:return key;
    }
}
static inline unsigned char sv_menu_keypad_text(SDL_Scancode code)
{
    switch(code){
    case SDL_SCANCODE_KP_4:return '4';
    case SDL_SCANCODE_KP_8:return '8';
    case SDL_SCANCODE_KP_6:return '6';
    case SDL_SCANCODE_KP_2:return '2';
    default:return 0;
    }
}
#endif
