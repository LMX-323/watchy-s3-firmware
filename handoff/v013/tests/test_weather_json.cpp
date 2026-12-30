#include "../Zhiyu/weather_data.hpp"
#include <cassert>
#include <cstdio>
#include <string>
using namespace lab;
int main(){
 WeatherReading r{}; auto parse=[&](const std::string&s){return weatherParse(s.c_str(),s.size(),r);};
 assert(parse("{\"current_condition\":[{\"temp_C\":\"-12\",\"weatherCode\":\"395\"}]}")&&r.sky==3&&r.celsius==-12);
 assert(parse("{\"current_condition\":[{\"temp_C\":\"+0\",\"weatherCode\":\"248\"}],\"other\":{\"bracket\":\"\\\"{[\"}}")&&r.sky==2&&r.celsius==0);
 for(auto s:{"{}","{\"current_condition\":[]}","{\"current_condition\":[{\"temp_C\":0,\"weatherCode\":\"113\"}]}","{\"current_condition\":[{\"temp_C\":\"61\",\"weatherCode\":\"113\"}]}","{\"current_condition\":[{\"temp_C\":\"0\",\"weatherCode\":\"396\"}]}","{\"current_condition\":[{\"temp_C\":\"0\",\"weatherCode\":\"113\"}]} garbage","{\"current_condition\":[{\"temp_C\":\"0\",\"weatherCode\":\"113\"}]"})assert(!parse(s));
 std::string nested(20,'[');nested+="0";nested.append(20,']');assert(!parse(nested));
 std::string embedded("{}\0{}",5);assert(!parse(embedded));
 puts("PASS actual cJSON weather parser: signed provider strings, complete document, malformed/oversize values, depth bound.");
}
