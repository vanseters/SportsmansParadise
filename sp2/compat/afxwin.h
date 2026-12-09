// Umbrella header replacing <afxwin.h> and friends.
#pragma once
#include "wintypes.h"
#include "afx_core.h"
#include "afx_coll.h"
#include "afx_wnd.h"
#include "dx.h"
#include "winapi.h"
#ifndef SP2_NO_MINMAX
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#endif
#ifndef __min
#define __min(a, b) (((a) < (b)) ? (a) : (b))
#define __max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#define __AFXWIN_H__ 1
