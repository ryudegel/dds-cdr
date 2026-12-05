#include "PrimitiveLayout.h"
#include <cstdlib>
#include <iostream>
using namespace dds::cdr::dss_adapter;
static void check(bool b){if(!b)std::abort();}
int main(){
    const size_t cap=64u*1024u*1024u;
    PrimitiveLayout p;
    size_t n=99;
    for(size_t width:{1u,2u,4u,8u}){
        check(make_layout(width,{},-1,cap,p));
        for(size_t bytes:{0u,65528u,65536u,131072u,1048576u,10485760u}){
            check(collection_count(p,bytes,n)&&n==bytes/width);
        }
        check(!collection_count(p,cap+width,n));
        if(width>1)check(!collection_count(p,65537,n));
    }
    check(make_layout(1,{},-1,cap,p));
    check(collection_count(p,65537,n)&&n==65537);
    check(make_layout(4,{256,256},0,cap,p));
    check(collection_count(p,262144,n)&&n==65536);
    check(!collection_count(p,262140,n));
    check(make_layout(8,{},3,cap,p));
    check(collection_count(p,24,n)&&n==3);
    check(!collection_count(p,32,n)&&n==3);
    check(!make_layout(8,{UINT32_MAX,UINT32_MAX},0,cap,p));
    check(!make_layout(1,{0},0,cap,p));
    check(!make_layout(1,{2},-1,cap,p));
    check(!make_layout(1,{},-2,cap,p));
    check(!make_layout(3,{},-1,cap,p));
    check(!make_layout(1,{},0,cap,p));
    check(!make_layout(8,{2},0,8,p));
    check(make_layout(8,{},-1,7,p)&&p.sequence_bound==0);
    check(collection_count(p,0,n)&&n==0);
    check(!collection_count(p,8,n));
    std::cout<<"primitive layout boundary checks passed\n";
}
