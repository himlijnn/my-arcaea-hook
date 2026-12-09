#pragma once

#include "game.hpp"

extern "C" int g_konzetsu_state[3] = {0, 0, 0};

void konzetsuApply(int index, int on)
{
    if (index < 1 || index > 3)
        return;
    g_konzetsu_state[index - 1] = on ? 1 : 0;
}
