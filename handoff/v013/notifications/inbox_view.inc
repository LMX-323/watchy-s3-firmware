// Included inside the existing MiteOS Chinese adapter; all pixels use the
// existing glyph provider/frame and no hardware effect.
const char* noticeApp(NotificationApp a){
 return a==NotificationApp::WeChat?"微信":a==NotificationApp::QQ?"QQ":"ChatGPT";
}
void noticeStamp(const State&s,const Notification&n,const Options&o,char (&b)[16]){
 b[0]=0;
 if(s.nowEpochSeconds<1577836800ULL||s.nowEpochSeconds>4102444800ULL||
    n.timestamp<1577836800ULL||n.timestamp>4102444800ULL||n.timestamp>s.nowEpochSeconds+60)return;
 const auto sec=uint64_t(int64_t(n.timestamp)+o.utcOffsetSeconds)%86400u;
 std::snprintf(b,sizeof b,"%02u:%02u",unsigned(sec/3600),unsigned(sec/60%60));
}
void messages(const State&s,const Navigation&n,const Options&o,bool active,hal::Frame& frame){
 title("通知");const auto count=active?inbox::count(s):0;
 if(!count||n.selectedNote>=count){center("暂无通知",100,105,head);center("等待新消息",100,148,sm);return;}
 char b[16];
 if(n.noteDetail){
  const auto& item=s.notifications[n.selectedNote];
  left(noticeApp(item.app),10,65,body,126);noticeStamp(s,item,o,b);if(b[0])right(b,190,65,sm,130);
  mDisplay.drawFastHLine(8,73,184,FOREGROUND_COLOR);
  if(o.showNotificationText&&item.text[0]){
   const size_t start=inbox::detailOffset(item,n.notePage);size_t at=start;
   for(unsigned row=0;row<inbox::DetailRows&&at<sizeof item.text&&item.text[at];++row){
    const size_t end=inbox::lineEnd(item,at);
    if(end<=at)break;
    preview(item.text+at,end-at,10,92+16*row,1,190);at=end;
   }
   std::snprintf(b,sizeof b,"%u/%u",unsigned(n.notePage+1),inbox::pages(item));center(b,100,163,sm);
  }else center(o.showNotificationText?"等待新消息":"内容已隐藏",100,126,body);
  return;
 }
 std::snprintf(b,sizeof b,"%u%s",unsigned(count),s.notificationOverflow?"+":"");right(b,192,43,sm,154);
 const auto first=inbox::first(n.selectedNote,count);
 for(unsigned row=0;row<inbox::Rows&&first+row<count;row++){
  const unsigned idx=first+row;const auto& item=s.notifications[idx];const int y=51+40*row;
  left(noticeApp(item.app),12,y+14,sm,125);noticeStamp(s,item,o,b);if(b[0])right(b,188,y+14,sm,130);
  if(o.showNotificationText&&item.text[0])preview(item.text,sizeof item.text,12,y+31,1,188);
  else left(o.showNotificationText?"等待新消息":"内容已隐藏",12,y+31,sm,188);
  if(idx==n.selectedNote)for(int yy=y;yy<y+38;++yy)for(int xx=8;xx<192;++xx)frame.pixel(xx,yy,!frame.ink(xx,yy));
  else mDisplay.drawFastHLine(8,y+38,184,FOREGROUND_COLOR);
 }
}
