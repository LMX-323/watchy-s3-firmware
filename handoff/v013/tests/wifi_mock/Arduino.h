#pragma once
#include <cstdint>
#include <string>
#include <vector>
extern uint32_t testNow;
inline uint32_t millis(){return testNow;}
struct TestSerial {std::vector<std::string> lines;void println(const char*s){lines.emplace_back(s);}};
extern TestSerial Serial;
