#pragma once

#include <windows.h>

#include "bass/bass.h"

namespace sx::bass {

bool Load();
bool Available();

int ErrorGetCode();
BOOL Init(int device, DWORD freq, DWORD flags, HWND win, const void* dsguid);
DWORD GetDevice();
HSAMPLE SampleLoad(BOOL mem, const void* file, QWORD offset, DWORD length, DWORD max, DWORD flags);
BOOL SampleFree(HSAMPLE handle);
DWORD SampleGetChannel(HSAMPLE handle, DWORD flags);
HSTREAM StreamCreateFile(BOOL mem, const void* file, QWORD offset, QWORD length, DWORD flags);
DWORD ChannelIsActive(DWORD handle);
BOOL ChannelGetInfo(DWORD handle, BASS_CHANNELINFO* info);
BOOL ChannelFree(DWORD handle);
BOOL ChannelPlay(DWORD handle, BOOL restart);
BOOL ChannelSetAttribute(DWORD handle, DWORD attrib, float value);

}
