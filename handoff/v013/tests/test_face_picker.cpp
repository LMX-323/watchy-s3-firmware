#include "face_picker.hpp"
#include <cassert>
#include <cstdio>
using namespace lab;
int main(){
 using E=FacePicker::Event;
 FacePicker p;DisplayPreferences prefs;
 // Physical upper-left BACK=2; lower-left MENU=1. PWR=8 must pass.
 assert(p.route(8,8,true,true,1)==E::Pass&&!p.busy());
 assert(p.route(2,0,true,true,50)==E::Pass&&!p.busy());
 assert(p.route(2,2,true,true,100)==E::Consume);
 assert(p.route(0,0,true,true,200)==E::Tap&&!p.busy());
 p.route(2,2,true,true,300);assert(p.route(0,3,false,true,400)==E::Consume&&!p.busy());
 assert(p.route(2,2,true,true,1000)==E::Consume);
 assert(p.route(0,2,true,true,1649)==E::Consume);
 assert(p.route(0,2,true,true,1650)==E::Enter&&p.preview()&&p.entryToast());p.remember(prefs);
 assert(p.route(0,2,true,false,4000)==E::Consume);
 assert(p.route(0,0,true,true,4100)==E::Consume);
 assert(p.route(0,0,true,true,5099)==E::Consume);
 assert(p.route(0,0,true,true,5100)==E::EntryDismiss&&p.preview()&&!p.toast());
 assert(p.route(4,4,true,false,5200)==E::Consume);
 assert(p.route(4,4,true,true,5300)==E::Previous);FacePicker::previous(prefs);assert(prefs.merchant==8);
 assert(p.route(8,8,true,true,5400)==E::Next);prefs.cycleFace();assert(!prefs.merchant&&!prefs.round&&!prefs.original);
 assert(p.route(1,1,true,false,5500)==E::Consume);
 assert(p.route(1,1,true,true,5600)==E::Apply&&p.toast()&&!p.entryToast());
 assert(p.route(0,0,true,false,10000)==E::Consume);assert(p.route(0,0,true,true,11000)==E::Consume);
 assert(p.route(0,0,true,true,11999)==E::Consume);assert(p.route(0,0,true,true,12000)==E::Dismiss&&!p.busy());
 p.route(2,2,true,true,13000);assert(p.route(0,2,true,true,13650)==E::Enter);p.remember(prefs);
 p.route(0,2,true,true,13700);assert(p.route(0,2,true,true,14700)==E::EntryDismiss);
 assert(p.route(2,2,true,true,14800)==E::Consume); // held initiating key cannot cancel
 p.route(0,0,true,true,14900);prefs.cycleFace();assert(p.route(2,2,true,false,15000)==E::Cancel&&!p.busy()&&!p.saved().round);
 assert(p.route(2,2,false,true,15500)==E::Pass);
 p.route(2,2,true,true,16000);p.route(0,2,true,true,16650);assert(p.route(0,3,false,true,16700)==E::Cancel);
 p.route(2,2,true,true,17000);p.route(0,2,true,true,17650);p.route(0,0,true,false,17700);assert(p.route(0,0,true,false,47650)==E::Cancel);
 p.route(2,2,true,true,48000);p.route(0,2,true,true,48650);p.route(0,0,true,true,48700);p.route(0,0,true,true,49700);assert(p.route(0,0,true,true,79700)==E::Cancel);
 puts("PASS physical BACK hold, short notification, PWR pass, chord, entry and apply ACK toasts, release, navigation, cancellation, timeout");
}
