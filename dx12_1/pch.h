#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <winsdkver.h>
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <sdkddkver.h>

#include <DirectXColors.h>
#include <DirectXMath.h>
#include <d2d1_3.h>
#include <d2d1effects_2.h>
#include <d3d11_3.h>
#include <d3d11on12.h>
#include <d3d12.h>
#include <dwrite_3.h>
#include <dxgi1_4.h>
#include <wincodec.h>
#include <wrl.h>
#include <wrl/client.h>


#include "Common\d3dx12.h"

#include <agile.h>
#include <concrt.h>
#include <memory>
#include <pix.h>
#include <string>
#include <vector>

#if defined(_DEBUG)
#include <dxgidebug.h>
#endif
