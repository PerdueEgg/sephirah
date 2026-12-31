#ifndef TYPE_H
#define TYPE_H
struct SDL_Renderer;
float type_wide(const char *say);               /* in the menu's own dots */
void type_draw(struct SDL_Renderer *to, float left, float top, float scale, float made, const char *say, unsigned color);
void type_forget(void);                         /* what draws them is about to go */
#endif
