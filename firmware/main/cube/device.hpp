#pragma once
#include "model.hpp"
namespace cube {
void audioRequest(int mode);
int audioStatus();
int audioProblem();
void networkStart();
void networkUpdate(Device &d,int64_t now);
void disconnectHelper();
bool sendShortcut(int slot,unsigned seq);
void browse(Device &d,int item);
}
