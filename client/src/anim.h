#pragma once
#include <string>

class CAnimBlendHierarchy;

namespace sx::anim {

void Init();
void Require(const std::string& ifpFile);
CAnimBlendHierarchy* Find(const std::string& ifpFile, const std::string& animName);

}
