#include "face_picker.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){
 using E=FacePicker::Event;
 FacePicker p;DisplayPreferences prefs;assert(p.route(8,8,true,true,100)==E::Consume);
 assert(p.route(0,0,true,true,200)==E::Tap&&!p.busy());
 assert(p.route(8,8,true,true,1000)==E::Consume);
 assert(p.route(0,8,true,true,1649)==E::Consume);
 assert(p.route(0,8,true,true,1650)==E::Enter&&p.preview());p.remember(prefs);
 assert(p.route(8,8,true,true,1700)==E::Consume);assert(p.route(0,0,true,true,1800)==E::Consume);
 assert(p.route(4,4,true,false,1900)==E::Consume);
 assert(p.route(4,4,true,true,2000)==E::Previous);FacePicker::previous(prefs);assert(prefs.merchant==8);
 assert(p.route(8,8,true,true,2200)==E::Next);prefs.cycleFace();assert(!prefs.merchant&&!prefs.round&&!prefs.original);
 assert(p.route(2,2,true,false,2300)==E::Consume);
 assert(p.route(2,2,true,true,2400)==E::Apply&&p.toast());
 assert(p.route(0,0,true,false,10000)==E::Consume);assert(p.route(0,0,true,true,11000)==E::Consume);
 assert(p.route(0,0,true,true,11999)==E::Consume);assert(p.route(0,0,true,true,12000)==E::Dismiss&&!p.busy());
 assert(p.route(8,8,true,true,13000)==E::Consume);assert(p.route(0,8,true,true,13650)==E::Enter);p.remember(prefs);p.route(0,0,true,true,13700);
 prefs.cycleFace();assert(p.route(1,1,true,false,13800)==E::Cancel&&!p.busy()&&!p.saved().round);
 assert(p.route(8,8,false,true,15000)==E::Pass);
 p.route(8,8,true,true,16000);p.route(0,8,true,true,16650);assert(p.route(0,0,false,true,16700)==E::Cancel);
 p.route(8,8,true,true,17000);p.route(0,8,true,true,17650);p.route(0,0,true,true,17700);assert(p.route(0,0,true,true,47650)==E::Cancel);
 puts("PASS short tap, held release, reverse wrap, ACK gate, apply, toast visible after ACK, cancellation, preemption, timeout");
}
