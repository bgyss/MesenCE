#pragma once

#include "pch.h"
#include "Debugger/DebugTypes.h"

#define DUMMYCPU
#define AtariCpu DummyAtariCpu
#include "Atari/AtariCpu.h"
#undef AtariCpu
#undef DUMMYCPU
