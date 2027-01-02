#pragma once
#include <SDL.h>
void overlayOwn(SDL_Window* w, unsigned long long id); void overlayLetFocus(); void overlayMove(int x, int y); void overlayPress(bool down); void overlayWheel(int n);      // id: the other window. Wheel: 120 is one notch
