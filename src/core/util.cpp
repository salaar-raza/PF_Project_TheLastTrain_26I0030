#include "..\..\include\util.h"

// Primitive helper utilities, clamping, and screen control
void clearScreen()
{
    cout << "\033[2J\033[1;1H" << flush;
}
