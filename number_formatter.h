#pragma once
#include <string>
namespace NumberFormatter {
inline std::string format(std::string s,unsigned locale,bool group){
  size_t i=0;
  if(!s.empty()&&(s[0]=='-'||s[0]=='+'))++i;
  const size_t start=i;
  while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;
  const size_t end=i;
  if(i<s.size()&&s[i]=='.'){
    ++i;
    while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;
  }
  if(i==start|| (end==start&&i==start+1))return s;
  if(i<s.size()&&(s[i]=='e'||s[i]=='E')){
    ++i;
    if(i<s.size()&&(s[i]=='-'||s[i]=='+'))++i;
    const size_t digits=i;
    while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;
    if(i==digits)return s;
  }
  if(i!=s.size())return s;
  if(end<s.size()&&s[end]=='.'&&!locale)s[end]=',';
  if(group&&end-start>3){
    const size_t groups=(end-start-1)/3;
    const size_t original=s.size();
    if(groups>s.max_size()-original)return s;
    s.resize(original+groups);
    for(size_t at=original;at>end;--at)s[at+groups-1]=s[at-1];
    size_t out=end+groups;
    unsigned count=0;
    for(size_t at=end;at>start;){
      s[--out]=s[--at];
      if(++count==3&&at>start){s[--out]=locale?',':'.';count=0;}
    }
  }
  return s;
}
}
