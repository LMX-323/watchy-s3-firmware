#include "../Zhiyu/wifi_protocol.hpp"
#include <cassert>
#include <string>
#include <cstdio>
using namespace lab;
int main(){
 WifiCredential c;
 assert(wifiParse("WIFI SET 61 3132333435363738",c));
 assert(c.ssidLen==1&&c.pskLen==8&&c.ssid[0]=='a');
 std::string max="WIFI SET ";for(int i=0;i<32;i++)max+="41";max+=' ';for(int i=0;i<63;i++)max+="61";
 assert(max.size()==200&&wifiParse(max.c_str(),c)&&c.ssidLen==32&&c.pskLen==63);
 for(auto line:{"WIFI SET 00 3132333435363738","WIFI SET 61 31323334","WIFI SET 61 0032333435363738",
   "WIFI SET 61 1F32333435363738","WIFI SET 61 3132333435363738 ","WIFI SET xx 3132333435363738",
   "WIFI SET 6 3132333435363738","WIFI SET 61 gg32333435363738","WIFI SET 61 3132333435363738\t",
   "WIFI SET 61 3132333435363738390","STATUS","WIFI SET 61 3132333435363738 00"})assert(!wifiParse(line,c));
 assert(c.ssidLen==0&&c.pskLen==0);
 assert(wifiElapsed(10,0xfffffff0u,26)&&!wifiElapsed(10,0xfffffff0u,27));
 puts("Wi-Fi bounded credential parser PASS");
}
