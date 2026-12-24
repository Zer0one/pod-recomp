#pragma once
#include "win32hle.h"
/* Winsock calls POD's TCP/IP driver makes that the toolkit does not provide. */
extern const win32hle_shim pod_winsock_shims[];
