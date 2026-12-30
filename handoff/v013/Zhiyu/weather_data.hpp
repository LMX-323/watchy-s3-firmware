#pragma once
#include "weather_cache.hpp"
#include <cJSON.h>
namespace lab {
inline bool weatherJsonInt(const cJSON* item,int&value){
 if(!cJSON_IsString(item)||!item->valuestring)return false;
 const char*p=item->valuestring;
 return weatherInt(p,value,3,true)&&!*p;
}
inline bool weatherParse(const char* body,size_t n,WeatherReading&out){
 if(!body||!n||body[n]||memchr(body,0,n))return false;
 // Bound parser recursion for malformed/hostile bodies even on a tiny stack.
 unsigned depth=0;bool quoted=false,escaped=false;
 for(size_t i=0;i<n;++i){
  char c=body[i];
  if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;continue;}
  if(c=='"')quoted=true;
  else if(c=='{'||c=='['){if(++depth>16)return false;}
  else if(c=='}'||c==']'){if(!depth)return false;--depth;}
 }
 if(quoted||depth)return false;
 cJSON* root=cJSON_ParseWithLengthOpts(body,n+1,nullptr,true);if(!root)return false;
 const cJSON* a=cJSON_GetObjectItemCaseSensitive(root,"current_condition");
 const cJSON* row=cJSON_IsArray(a)?cJSON_GetArrayItem(a,0):nullptr;
 int temp,code;const bool valid=cJSON_IsObject(row)&&weatherJsonInt(cJSON_GetObjectItemCaseSensitive(row,"temp_C"),temp)
 &&weatherJsonInt(cJSON_GetObjectItemCaseSensitive(row,"weatherCode"),code)&&weatherCode(code,temp,out);
 cJSON_Delete(root);return valid;
}
}
