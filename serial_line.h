#pragma once
// One printable ASCII command per line. Reject the entire malformed line.
struct SerialLine {
 int command=-1;
 bool rejected=false;
 constexpr int feed(int c){
  if(c<0)return -1;
  if(c=='\r'||c=='\n'){
   const int result=rejected?-1:command;
   command=-1;rejected=false;return result;
  }
  if(c<32||c>126||command>=0)rejected=true;
  else command=c;
  return -1;
 }
};
constexpr bool serialLineTests(){
 SerialLine s;
 if(s.feed('r')!=-1||s.feed('\r')!='r'||s.feed('\n')!=-1)return false;
 s.feed('r');for(int i=0;i<100;++i)s.feed('x');
 if(s.feed('\n')!=-1)return false;
 s.feed(0);s.feed('r');if(s.feed('\n')!=-1)return false;
 return s.feed('b')==-1&&s.feed('\n')=='b';
}
static_assert(serialLineTests(),"Serial framing");
