#include "..\..\include\util.h"
#include<iostream>

using namespace std;

// Primitive helper utilities, clamping, and screen control
void clearScreen()
{
    cout << "\033[2J\033[1;1H" << flush;
}
