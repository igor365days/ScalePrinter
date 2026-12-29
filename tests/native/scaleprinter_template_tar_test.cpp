#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <stdio.h>
#include <vector>
#include <zlib.h>
#include "../../applications/scaleprinter/scaleprinter_template_tar.h"

using namespace scaleprinter;

struct ArchiveReader { const std::vector<uint8_t>* bytes; };
static bool readAt(void* context,size_t offset,uint8_t* output,size_t length){
    ArchiveReader* r=static_cast<ArchiveReader*>(context);
    if(!r||!r->bytes||offset>r->bytes->size()||length>r->bytes->size()-offset)return false;
    memcpy(output,r->bytes->data()+offset,length);return true;
}
static void be32(std::vector<uint8_t>& out,uint32_t v){
    out.push_back(static_cast<uint8_t>(v>>24));out.push_back(static_cast<uint8_t>(v>>16));
    out.push_back(static_cast<uint8_t>(v>>8));out.push_back(static_cast<uint8_t>(v));
}
static uint32_t crc(const uint8_t* data,size_t length){
    uint32_t value=0xFFFFFFFFUL;
    for(size_t i=0;i<length;++i)value=templateTarCrcUpdate(value,data[i]);
    return value^0xFFFFFFFFUL;
}
static void chunk(std::vector<uint8_t>& png,const char* type,
                  const std::vector<uint8_t>& data){
    be32(png,static_cast<uint32_t>(data.size()));
    const size_t crcStart=png.size();
    png.insert(png.end(),type,type+4);
    png.insert(png.end(),data.begin(),data.end());
    be32(png,crc(png.data()+crcStart,png.size()-crcStart));
}
static std::vector<uint8_t> makePng(uint32_t width,uint32_t height){
    std::vector<uint8_t> png={137,80,78,71,13,10,26,10};
    std::vector<uint8_t> ihdr;be32(ihdr,width);be32(ihdr,height);
    ihdr.push_back(8);ihdr.push_back(6);ihdr.push_back(0);ihdr.push_back(0);ihdr.push_back(0);
    chunk(png,"IHDR",ihdr);
    std::vector<uint8_t> raw(static_cast<size_t>(height)*(1+static_cast<size_t>(width)*4),255);
    for(uint32_t y=0;y<height;++y)raw[static_cast<size_t>(y)*(1+static_cast<size_t>(width)*4)]=0;
    uLongf compressedLength=compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> compressed(compressedLength);
    assert(compress2(compressed.data(),&compressedLength,raw.data(),
                     static_cast<uLong>(raw.size()),Z_BEST_SPEED)==Z_OK);
    compressed.resize(compressedLength);chunk(png,"IDAT",compressed);chunk(png,"IEND",{});
    return png;
}
static void octal(uint8_t* out,size_t length,size_t value){
    char text[32];snprintf(text,sizeof(text),"%0*lo",static_cast<int>(length-1),
                           static_cast<unsigned long>(value));
    memset(out,0,length);memcpy(out,text,length-1);out[length-1]=' ';
}
static std::vector<uint8_t> tarHeader(const std::string& name,size_t size){
    std::vector<uint8_t> h(512,0);memcpy(h.data(),name.c_str(),name.size());
    octal(h.data()+100,8,0644);octal(h.data()+108,8,0);octal(h.data()+116,8,0);
    octal(h.data()+124,12,size);octal(h.data()+136,12,0);
    memset(h.data()+148,' ',8);h[156]='0';memcpy(h.data()+257,"ustar",5);
    h[262]=0;h[263]='0';h[264]='0';
    size_t sum=0;for(uint8_t b:h)sum+=b;
    char checksum[8];snprintf(checksum,sizeof(checksum),"%06lo",static_cast<unsigned long>(sum));
    memcpy(h.data()+148,checksum,6);h[154]=' ';h[155]=0;return h;
}
static void addFile(std::vector<uint8_t>& tar,const std::string& name,
                    const std::vector<uint8_t>& data){
    std::vector<uint8_t> h=tarHeader(name,data.size());tar.insert(tar.end(),h.begin(),h.end());
    tar.insert(tar.end(),data.begin(),data.end());
    while(tar.size()%512)tar.push_back(0);
}
static const char* passport=R"json({
 "format":"label-template","package_format_version":1,"project_schema_version":1,
 "metadata":{"name":"58x60_standard","display_name":"Standard","description":"TAR V1 test"},
 "size":{"width_mm":58,"height_mm":60,"dpi":203,"width_dots":464,"height_dots":480},
 "fields":[
  {"id":"FN1","name":"Name","type":"text","required":true},
  {"id":"FN2","name":"Weight","type":"weight","required":true},
  {"id":"FN3","name":"Composition","type":"text","required":false},
  {"id":"FN4","name":"Price","type":"price","required":true},
  {"id":"FN5","name":"Sum","type":"sum","required":true},
  {"id":"FN6","name":"Barcode","type":"ean13","required":true}
 ],
 "editor":{"version":1,"encoding":"^CI33","sample_data":{},"selected_object_id":"fn1","objects":[
  {"id":"fn1","name":"Name","fn":"FN1","form":"PRODUCT_NAME","type":"text","x":0,"y":0,"w":444,"h":60,"font":20,"multiline":true},
  {"id":"fn2","name":"Weight","fn":"FN2","form":"WORKING","type":"text","x":0,"y":60,"w":200,"h":30,"font":20,"multiline":true},
  {"id":"fn3","name":"Composition","fn":"FN3","form":"WORKING","type":"text","x":0,"y":90,"w":444,"h":200,"font":20,"multiline":true},
  {"id":"fn4","name":"Price","fn":"FN4","form":"WORKING","type":"text","x":0,"y":300,"w":200,"h":30,"font":20,"multiline":true},
  {"id":"fn5","name":"Sum","fn":"FN5","form":"WORKING","type":"text","x":0,"y":330,"w":200,"h":30,"font":20,"multiline":true},
  {"id":"fn6","name":"Barcode","fn":"FN6","form":"WORKING","type":"barcode","x":220,"y":360,"w":200,"h":80,"module":2},
  {"id":"line1","name":"Rule","form":"WORKING","type":"line-h","x":0,"y":290,"w":444,"h":2,"thickness":2}
 ]},
 "integrity":{"algorithm":"sha256","zpl":"0000000000000000000000000000000000000000000000000000000000000000","png":"0000000000000000000000000000000000000000000000000000000000000000","json":"0000000000000000000000000000000000000000000000000000000000000000"}
})json";
static std::string zpl(){
 return "^XA\n^PW464\n^LL480\n^CI33\n^DFE:PRODUCT_NAME.ZPL\n^FO0,0\n^TBN,444,60,0,0,0\n^FN1\n^FS\n^XZ\n"
        "^XA\n^PW464\n^LL480\n^CI33\n^DFE:WORKING.ZPL\n^TBN,444,60,0,0,0\n^FN2\n^FN3\n^FN4\n^FN5\n^BEN,75,Y,N\n^FN6\n^XZ\n";
}
static std::string digestHex(const uint8_t* bytes,size_t length){
    TemplateTarSha256 sha;templateTarShaInit(sha);templateTarShaUpdate(sha,bytes,length);
    uint8_t digest[32];templateTarShaFinal(sha,digest);
    static const char hex[]="0123456789abcdef";std::string out;out.reserve(64);
    for(uint8_t value:digest){out.push_back(hex[value>>4]);out.push_back(hex[value&15]);}
    return out;
}
static void replaceDigest(std::string& json,const char* key,const std::string& value){
    const std::string marker=std::string("\"")+key+"\":\""+std::string(64,'0')+"\"";
    const size_t at=json.find(marker);assert(at!=std::string::npos);
    json.replace(at,marker.size(),std::string("\"")+key+"\":\""+value+"\"");
}
static std::string makeJson(const std::string& print,const std::vector<uint8_t>& png){
    std::string json=passport;
    replaceDigest(json,"zpl",digestHex(reinterpret_cast<const uint8_t*>(print.data()),print.size()));
    replaceDigest(json,"png",digestHex(png.data(),png.size()));
    replaceDigest(json,"json",digestHex(reinterpret_cast<const uint8_t*>(json.data()),json.size()));
    return json;
}
static void testSha256(){
    const char abc[]="abc";
    assert(digestHex(reinterpret_cast<const uint8_t*>(abc),3)==
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}
static std::vector<uint8_t> makeArchive(){
    std::vector<uint8_t> tar;const std::string print=zpl();const std::vector<uint8_t> png=makePng(464,480);
    const std::string json=makeJson(print,png);
    addFile(tar,"58x60_standard.zpl",std::vector<uint8_t>(print.begin(),print.end()));
    addFile(tar,"58x60_standard.png",png);
    addFile(tar,"58x60_standard.json",std::vector<uint8_t>(json.begin(),json.end()));
    tar.resize(tar.size()+1024,0);return tar;
}
int main(){
    testSha256();
    std::vector<uint8_t> archive=makeArchive();ArchiveReader reader={&archive};
    TemplateTarInfo info={};
    uint8_t h[512];char memberName[64];size_t memberSize=0;
    assert(templateTarRead(readAt,&reader,0,h,512));
    assert(templateTarValidateHeader(h,memberName,sizeof(memberName),memberSize));
    TemplateTarMember zplMember={512,memberSize};
    const size_t pngHeaderAt=512+((memberSize+511)&~static_cast<size_t>(511));
    assert(templateTarRead(readAt,&reader,pngHeaderAt,h,512));
    assert(templateTarValidateHeader(h,memberName,sizeof(memberName),memberSize));
    TemplateTarMember pngMember={pngHeaderAt+512,memberSize};
    const size_t jsonHeaderAt=pngHeaderAt+512+((memberSize+511)&~static_cast<size_t>(511));
    assert(templateTarRead(readAt,&reader,jsonHeaderAt,h,512));
    assert(templateTarValidateHeader(h,memberName,sizeof(memberName),memberSize));
    TemplateTarMember jsonMember={jsonHeaderAt+512,memberSize};
    std::vector<uint8_t> jsonBytes( memberSize );
    assert(templateTarRead(readAt,&reader,jsonMember.dataOffset,jsonBytes.data(),jsonBytes.size()));
    assert(templateTarValidateJson(jsonBytes.data(),jsonBytes.size(),info));
    assert(templateTarValidateZpl(readAt,&reader,zplMember,info));
    assert(templateTarValidatePng(readAt,&reader,pngMember,info.widthDots,info.heightDots));
    assert(templateTarValidate(readAt,&reader,archive.size(),info));
    assert(strcmp(info.id,"58x60_standard")==0);
    assert(strcmp(info.displayName,"Standard")==0);
    assert(info.widthDots==464&&info.heightDots==480&&info.dpi==203);
    assert(info.projectSchemaVersion==1);
    const std::string validPrint=zpl();
    const std::vector<uint8_t> validPng=makePng(464,480);
    std::string futureJson=makeJson(validPrint,validPng);
    const std::string schemaMarker="\"project_schema_version\":1";
    const size_t schemaAt=futureJson.find(schemaMarker);
    assert(schemaAt!=std::string::npos);
    futureJson.replace(schemaAt,schemaMarker.size(),"\"project_schema_version\":2");
    const std::string jsonDigestPrefix="\"json\":\"";
    const size_t digestAt=futureJson.find(jsonDigestPrefix);
    assert(digestAt!=std::string::npos);
    futureJson.replace(digestAt+jsonDigestPrefix.size(),64,std::string(64,'0'));
    replaceDigest(futureJson,"json",digestHex(
        reinterpret_cast<const uint8_t*>(futureJson.data()),futureJson.size()));
    std::vector<uint8_t> futureArchive;
    addFile(futureArchive,"58x60_standard.zpl",
        std::vector<uint8_t>(validPrint.begin(),validPrint.end()));
    addFile(futureArchive,"58x60_standard.png",validPng);
    addFile(futureArchive,"58x60_standard.json",
        std::vector<uint8_t>(futureJson.begin(),futureJson.end()));
    futureArchive.resize(futureArchive.size()+1024,0);
    ArchiveReader futureReader={&futureArchive};
    TemplateTarInfo futureInfo={};
    assert(templateTarValidate(readAt,&futureReader,futureArchive.size(),futureInfo));
    assert(futureInfo.projectSchemaVersion==2);

    // Each member is protected by its exact SHA-256 byte stream.
    std::vector<uint8_t> tampered=archive;ArchiveReader tamperedReader={&tampered};
    tampered[512+10]^=1;
    assert(!templateTarValidate(readAt,&tamperedReader,tampered.size(),info));
    tampered=archive;tamperedReader.bytes=&tampered;
    tampered[pngHeaderAt+512+40]^=1;
    assert(!templateTarValidate(readAt,&tamperedReader,tampered.size(),info));
    tampered=archive;tamperedReader.bytes=&tampered;
    tampered[jsonMember.dataOffset+info.jsonDigestOffset]^=1;
    assert(!templateTarValidate(readAt,&tamperedReader,tampered.size(),info));

    std::string escapedPassport=passport;
    const size_t displayAt=escapedPassport.find("\"Standard\"");
    assert(displayAt!=std::string::npos);
    escapedPassport.replace(displayAt,10,"\"\\u0422\\u0435\\u0441\\u0442\"");
    TemplateTarInfo escapedInfo={};
    assert(templateTarValidateJson(reinterpret_cast<const uint8_t*>(escapedPassport.data()),
                                   escapedPassport.size(),escapedInfo));
    assert(strcmp(escapedInfo.displayName,"Тест")==0);
    std::string inconsistentSize=passport;
    const size_t dotsAt=inconsistentSize.find("\"height_dots\":480");
    assert(dotsAt!=std::string::npos);
    inconsistentSize.replace(dotsAt,17,"\"height_dots\":470");
    TemplateTarInfo inconsistentInfo={};
    assert(!templateTarValidateJson(reinterpret_cast<const uint8_t*>(inconsistentSize.data()),
                                    inconsistentSize.size(),inconsistentInfo));

    std::vector<uint8_t> bad=archive;bad[0]^=1;ArchiveReader badReader={&bad};
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    std::string invalidJson=passport;
    const size_t versionAt=invalidJson.find("\"package_format_version\":1");
    assert(versionAt!=std::string::npos);
    invalidJson.replace(versionAt,std::string("\"package_format_version\":1").size(),"\"package_format_version\":2");
    bad.clear();
    const std::string print=zpl();
    addFile(bad,"58x60_standard.zpl",std::vector<uint8_t>(print.begin(),print.end()));
    addFile(bad,"58x60_standard.png",makePng(464,480));
    addFile(bad,"58x60_standard.json",std::vector<uint8_t>(invalidJson.begin(),invalidJson.end()));
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    bad=archive;
    // Corrupt a required FN in the stored ZPL while keeping the TAR header valid.
    const std::string marker="^FN6";
    const std::string all(bad.begin(),bad.end());
    const size_t fn=all.find(marker);
    assert(fn!=std::string::npos);
    bad[fn+3]='9';badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    // Non-zero TAR data padding is rejected.
    bad=archive;
    const size_t zplSize=zpl().size();
    assert(zplSize<512);
    bad[512+zplSize]=1;badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    // Reordered, nested, missing, extra and truncated members are rejected.
    const std::string printText=zpl();
    bad.clear();
    addFile(bad,"58x60_standard.png",makePng(464,480));
    addFile(bad,"58x60_standard.zpl",std::vector<uint8_t>(printText.begin(),printText.end()));
    const std::string jsonText=makeJson(printText,makePng(464,480));
    addFile(bad,"58x60_standard.json",std::vector<uint8_t>(jsonText.begin(),jsonText.end()));
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    bad.clear();
    addFile(bad,"folder/58x60_standard.zpl",std::vector<uint8_t>(printText.begin(),printText.end()));
    addFile(bad,"58x60_standard.png",makePng(464,480));
    addFile(bad,"58x60_standard.json",std::vector<uint8_t>(jsonText.begin(),jsonText.end()));
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    bad.clear();
    addFile(bad,"58x60_standard.zpl",std::vector<uint8_t>(printText.begin(),printText.end()));
    addFile(bad,"58x60_standard.png",makePng(464,480));
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    bad=archive;bad.pop_back();badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    bad=archive;bad.resize(bad.size()-1024);
    addFile(bad,"extra.txt",std::vector<uint8_t>{'x'});
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    std::string mismatchedPassport=jsonText;
    const size_t idAt=mismatchedPassport.find("58x60_standard");
    assert(idAt!=std::string::npos);
    mismatchedPassport.replace(idAt,14,"other_template");
    bad.clear();
    addFile(bad,"58x60_standard.zpl",std::vector<uint8_t>(printText.begin(),printText.end()));
    addFile(bad,"58x60_standard.png",makePng(464,480));
    addFile(bad,"58x60_standard.json",std::vector<uint8_t>(mismatchedPassport.begin(),mismatchedPassport.end()));
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));

    bad.clear();
    addFile(bad,"58x60_standard.zpl",std::vector<uint8_t>(printText.begin(),printText.end()));
    addFile(bad,"58x60_standard.png",makePng(463,480));
    addFile(bad,"58x60_standard.json",std::vector<uint8_t>(jsonText.begin(),jsonText.end()));
    bad.resize(bad.size()+1024,0);badReader.bytes=&bad;
    assert(!templateTarValidate(readAt,&badReader,bad.size(),info));
    return 0;
}
