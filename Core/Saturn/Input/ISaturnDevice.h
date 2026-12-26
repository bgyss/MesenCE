#pragma once
#include "BeetleSaturn/Interface/SaturnCore.h"

class ISaturnDevice
{
public:
	virtual ~ISaturnDevice() = default;

	//input: the size of the picture is already set
	virtual void GetDeviceInput(SaturnDeviceInput& input) = 0;
};
