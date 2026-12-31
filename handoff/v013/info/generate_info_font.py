"""Generate a small one-bit Noto Sans SC subset for Information UI only.
The full TTF is not distributed. See INFO_FONT_LICENSE.txt.
"""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import argparse,hashlib
SOURCE_SHA="763146584cf0710223441356b4395e279021b0806c196614377a7a0174ae074a"
CHARS=("天气日历定位晴朗多云阴雨雪雾霾雷阵小中大暴风霜冻清夜间晨午傍晚局部转有无未知"
"今明昨星期周一二三四五六上下午月日時分秒温度城市地区县省自治区"
"北京上海天津重庆广州深圳杭州南京成都武汉西安苏州济南郑州合肥福州厦门昆明长沙南昌太原兰州"
"贵阳海口沈阳大连长春哈尔滨石家庄呼和浩特南宁银川西宁拉萨乌鲁木齐香港澳门台北"
"实验记录课题组会议样品分析工作学习待办提醒计划模拟测试事项学校研究项目安排预约论文报告讨论"
"出行到达离开生日聚餐休息运动健康课程地点时间备注首页详情概况上下页暂无未同步更新")
def emit(path):
 data=path.read_bytes();assert hashlib.sha256(data).hexdigest()==SOURCE_SHA,"Font input mismatch"
 out=["// InfoD Native CJK, derived from Noto Sans SC 2.04 (SIL OFL 1.1).",
 "// Native 1bpp raster at 11/12/13/15/16/28/48px, no scaling. See INFO_FONT_LICENSE.txt."]
 for size,name in [(16,"kInfoNative16"),(28,"kInfoNative28"),(48,"kInfoWeather48"),(13,"kInfoOpticalSmall"),(12,"kInfoFooterSmall")]:
  font=ImageFont.truetype(str(path),size)
  font.set_variation_by_axes([400 if size in (12,13) else 650 if size==48 else 500])
  latin=ImageFont.truetype(str(path),15 if size==13 else 13) if size in (12,13) else font
  if size in (12,13):latin.set_variation_by_axes([400])
  slash=ImageFont.truetype(str(path),11) if size==13 else font
  if size==13:slash.set_variation_by_axes([400])
  glyphs=[];pixels=[]
  for c in sorted(set("0123456789:更新" if size==12 else "0123456789:/天气日历定位更新" if size==13 else "0123456789-" if size==48 else CHARS+("?" if size==28 else "")),key=ord):
   im=Image.new('1',(size*4,size*4),0);d=ImageDraw.Draw(im);d.fontmode='1'
   x=size;y=size*2;face=slash if size==13 and c=='/' else latin if size in (12,13) and ord(c)<128 else font;d.text((x,y),c,font=face,fill=1,anchor='ls')
   box=im.getbbox()
   if not box:continue
   crop=im.crop(box);w,h=crop.size;stride=(w+7)//8
   glyphs.append((ord(c),len(pixels),w,h,round(face.getlength(c)),box[0]-x,-h if size==13 and c=="/" else box[1]-y))
   for row in range(h):
    for byte in range(stride):
     v=0
     for col in range(8):
      i=byte*8+col
      if i<w and crop.getpixel((i,row)):v|=0x80>>col
     pixels.append(v)
  out.append("static const Glyph "+name+"Glyphs[] = {")
  out.extend("    {"+",".join(map(str,g))+"}," for g in glyphs);out.append("};")
  out.append("static const uint8_t "+name+"Pixels[] = {")
  out.extend("    "+",".join("0x%02x"%v for v in pixels[i:i+24])+"," for i in range(0,len(pixels),24));out.append("};")
  print(size,len(glyphs),len(pixels))
 return "\n".join(out)+"\n"
if __name__=="__main__":
 p=argparse.ArgumentParser();p.add_argument('font',type=Path);p.add_argument('out',type=Path);a=p.parse_args()
 a.out.write_text(emit(a.font),encoding='utf-8',newline='\n')
