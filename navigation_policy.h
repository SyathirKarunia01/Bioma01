#pragma once
namespace NavigationPolicy {
constexpr bool gameTickAllowed(bool launcher, int page, int arcadePage, bool storage, bool reader){
 return !launcher&&page==arcadePage&&!storage&&!reader;
}
enum class Notice { Keep, Open, Close };
constexpr Notice storageNotice(bool visible,bool expired,bool launcher,bool storageOpen,
                               bool reader,bool display,bool pending){
 // A queued warning cannot replace an expiring warning in the same dispatch.
 if(visible)return expired?Notice::Close:Notice::Keep;
 return launcher&&!storageOpen&&!reader&&display&&pending?Notice::Open:Notice::Keep;
}
static_assert(gameTickAllowed(false,200,200,false,false));
static_assert(!gameTickAllowed(true,200,200,false,false));
static_assert(!gameTickAllowed(false,11,200,false,false));
static_assert(!gameTickAllowed(false,200,200,true,false));
static_assert(!gameTickAllowed(false,200,200,false,true));
static_assert(storageNotice(false,false,true,false,false,true,true)==Notice::Open);
static_assert(storageNotice(true,true,true,false,false,true,true)==Notice::Close);
static_assert(storageNotice(true,false,true,false,false,true,true)==Notice::Keep);
static_assert(storageNotice(false,false,false,false,false,true,true)==Notice::Keep);
static_assert(storageNotice(false,false,true,true,false,true,true)==Notice::Keep);
static_assert(storageNotice(false,false,true,false,true,true,true)==Notice::Keep);
static_assert(storageNotice(false,false,true,false,false,false,true)==Notice::Keep);
static_assert(storageNotice(false,false,true,false,false,true,false)==Notice::Keep);
}
