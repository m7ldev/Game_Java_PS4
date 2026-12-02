/* host test: PS4 calls replaced; PS4_SCRIPT="..." drives the pad, one step every 6 reads:
   U D L R x o t s q(L1) w(R1) O(OPTIONS) T(touch pad) X(hold cross 12 steps) '.' nothing, S screenshot, Q quit */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "orbis/Pad.h"
#include "orbis/UserService.h"
#include "orbis/SystemService.h"
int32_t sceUserServiceInitialize(void *p) { (void)p; return 0; }
int32_t sceUserServiceGetInitialUser(int32_t *u) { *u = 0x1000; return 0; }
int32_t scePadInit(void) { return 0; }
int32_t scePadOpen(int32_t u, int32_t t, int32_t i, void *p) { (void)u; (void)t; (void)i; (void)p; return 1; }
static int shots;
int32_t scePadReadState(int32_t h, OrbisPadData *d)
{
    (void)h;
    static int calls, pos, hold;
    static unsigned cur;
    static int stick;
    const char *sc = getenv("PS4_SCRIPT");
    memset(d, 0, sizeof(*d));
    d->connected = 1; d->leftStick.x = d->leftStick.y = 128; d->rightStick.x = d->rightStick.y = 128;
    if (!sc) return 0;
    if (++calls % 6 == 0) {
        if (hold > 0) hold--;
        else {
            cur = 0;
            char c = sc[pos];
            if (c) pos++;
            switch (c) {
            case 'U': cur = ORBIS_PAD_BUTTON_UP; break; case 'D': cur = ORBIS_PAD_BUTTON_DOWN; break;
            case 'L': cur = ORBIS_PAD_BUTTON_LEFT; break; case 'R': cur = ORBIS_PAD_BUTTON_RIGHT; break;
            case 'x': cur = ORBIS_PAD_BUTTON_CROSS; break; case 'o': cur = ORBIS_PAD_BUTTON_CIRCLE; break;
            case 't': cur = ORBIS_PAD_BUTTON_TRIANGLE; break; case 's': cur = ORBIS_PAD_BUTTON_SQUARE; break;
            case 'q': cur = ORBIS_PAD_BUTTON_L1; break; case 'w': cur = ORBIS_PAD_BUTTON_R1; break;
            case 'O': cur = ORBIS_PAD_BUTTON_OPTIONS; break; case 'T': cur = ORBIS_PAD_BUTTON_TOUCH_PAD; break;
            case 'X': cur = ORBIS_PAD_BUTTON_CROSS; hold = 12; break;
            case 'E': cur = ORBIS_PAD_BUTTON_OPTIONS | ORBIS_PAD_BUTTON_TOUCH_PAD; hold = 60; break;
            case 'J': stick = 10; break;
            case 'K': stick = -4; break;
            case 'S': {
                SDL_Window *w = SDL_GetWindowFromID(1);
                SDL_Renderer *r = w ? SDL_GetRenderer(w) : NULL;
                if (r) {
                    int ow, oh; SDL_GetRendererOutputSize(r, &ow, &oh);
                    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
                    SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch);
                    char p[256]; snprintf(p, sizeof(p), "%s/ps4shot%d.bmp", getenv("PS4_SHOTDIR") ? getenv("PS4_SHOTDIR") : ".", shots++);
                    SDL_SaveBMP(sf, p); SDL_FreeSurface(sf);
                    fprintf(stderr, "[stub] screenshot %s\n", p);
                }
                break;
            }
            case 'Q': fprintf(stderr, "[stub] quit\n"); exit(0);
            }
        }
    }
    d->buttons = cur;
    if (stick > 0) { d->leftStick.x = 230; d->leftStick.y = 200; if (calls % 6 == 0) stick--; }
    if (stick < 0) { d->leftStick.x = 20; d->leftStick.y = 70; if (calls % 6 == 0) stick++; }
    return 0;
}
int32_t sceSystemServiceLoadExec(const char *path, const char *args[]) { (void)args; fprintf(stderr, "[stub] LoadExec %s\n", path); return -1; }
int32_t sceSystemServiceHideSplashScreen(void) { fprintf(stderr, "[stub] HideSplashScreen\n"); return 0; }
uint32_t sceSysmoduleLoadModuleInternal(uint32_t id) { (void)id; return 0; }
