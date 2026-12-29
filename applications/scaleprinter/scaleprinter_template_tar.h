#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

namespace scaleprinter {

static const size_t TEMPLATE_TAR_MAX_ARCHIVE_BYTES = 262144;
static const size_t TEMPLATE_TAR_MAX_ZPL_BYTES = 4096;
static const size_t TEMPLATE_TAR_MAX_PNG_BYTES = 196608;
static const size_t TEMPLATE_TAR_MAX_JSON_BYTES = 4096;
static const size_t TEMPLATE_TAR_VALIDATION_CAPACITY = TEMPLATE_TAR_MAX_JSON_BYTES + 1;
static const uint8_t TEMPLATE_TAR_MAX_OBJECTS = 16;

typedef bool (*TemplateTarReadAt)(void* context, size_t offset,
                                  uint8_t* output, size_t length);

struct TemplateTarMember {
    size_t dataOffset;
    size_t size;
};

struct TemplateTarInfo {
    char id[48];
    char displayName[256];
    char description[256];
    uint16_t widthMm;
    uint16_t heightMm;
    uint16_t dpi;
    uint16_t widthDots;
    uint16_t heightDots;
    TemplateTarMember zpl;
    TemplateTarMember png;
    TemplateTarMember json;
    bool productNeedsTbn;
    bool workingNeedsTbn;
    bool hasBarcode;
    uint16_t projectSchemaVersion;
    size_t jsonDigestOffset;
    char zplSha256[65];
    char pngSha256[65];
    char jsonSha256[65];
};

static uint8_t templateTarIoBuffer[256];
static char templateTarValidationBuffer[TEMPLATE_TAR_VALIDATION_CAPACITY];
static char templateTarObjectIds[TEMPLATE_TAR_MAX_OBJECTS][24];

inline bool templateTarRead(TemplateTarReadAt readAt, void* context,
                            size_t offset, uint8_t* output, size_t length)
{
    return readAt != nullptr && output != nullptr &&
           readAt(context, offset, output, length);
}

inline uint32_t templateTarReadBe32(const uint8_t* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

inline uint32_t templateTarCrcUpdate(uint32_t crc, uint8_t value)
{
    crc ^= value;
    for (uint8_t bit = 0; bit < 8; ++bit)
        crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1UL)));
    return crc;
}


struct TemplateTarSha256 {
    uint32_t state[8];
    uint64_t bitLength;
    uint8_t block[64];
    size_t blockLength;
};

inline uint32_t templateTarShaRotate(uint32_t value,uint8_t bits)
{
    return (value>>bits)|(value<<(32-bits));
}

inline void templateTarShaTransform(TemplateTarSha256& context,const uint8_t* block)
{
    static const uint32_t k[64]={
        0x428a2f98UL,0x71374491UL,0xb5c0fbcfUL,0xe9b5dba5UL,
        0x3956c25bUL,0x59f111f1UL,0x923f82a4UL,0xab1c5ed5UL,
        0xd807aa98UL,0x12835b01UL,0x243185beUL,0x550c7dc3UL,
        0x72be5d74UL,0x80deb1feUL,0x9bdc06a7UL,0xc19bf174UL,
        0xe49b69c1UL,0xefbe4786UL,0x0fc19dc6UL,0x240ca1ccUL,
        0x2de92c6fUL,0x4a7484aaUL,0x5cb0a9dcUL,0x76f988daUL,
        0x983e5152UL,0xa831c66dUL,0xb00327c8UL,0xbf597fc7UL,
        0xc6e00bf3UL,0xd5a79147UL,0x06ca6351UL,0x14292967UL,
        0x27b70a85UL,0x2e1b2138UL,0x4d2c6dfcUL,0x53380d13UL,
        0x650a7354UL,0x766a0abbUL,0x81c2c92eUL,0x92722c85UL,
        0xa2bfe8a1UL,0xa81a664bUL,0xc24b8b70UL,0xc76c51a3UL,
        0xd192e819UL,0xd6990624UL,0xf40e3585UL,0x106aa070UL,
        0x19a4c116UL,0x1e376c08UL,0x2748774cUL,0x34b0bcb5UL,
        0x391c0cb3UL,0x4ed8aa4aUL,0x5b9cca4fUL,0x682e6ff3UL,
        0x748f82eeUL,0x78a5636fUL,0x84c87814UL,0x8cc70208UL,
        0x90befffaUL,0xa4506cebUL,0xbef9a3f7UL,0xc67178f2UL
    };
    uint32_t w[64];
    for(uint8_t i=0;i<16;++i)
        w[i]=(static_cast<uint32_t>(block[i*4])<<24)|
             (static_cast<uint32_t>(block[i*4+1])<<16)|
             (static_cast<uint32_t>(block[i*4+2])<<8)|
             static_cast<uint32_t>(block[i*4+3]);
    for(uint8_t i=16;i<64;++i){
        const uint32_t a=w[i-15],b=w[i-2];
        const uint32_t s0=templateTarShaRotate(a,7)^templateTarShaRotate(a,18)^(a>>3);
        const uint32_t s1=templateTarShaRotate(b,17)^templateTarShaRotate(b,19)^(b>>10);
        w[i]=w[i-16]+s0+w[i-7]+s1;
    }
    uint32_t a=context.state[0],b=context.state[1],c=context.state[2],d=context.state[3];
    uint32_t e=context.state[4],f=context.state[5],g=context.state[6],h=context.state[7];
    for(uint8_t i=0;i<64;++i){
        const uint32_t s1=templateTarShaRotate(e,6)^templateTarShaRotate(e,11)^templateTarShaRotate(e,25);
        const uint32_t choose=(e&f)^(~e&g);
        const uint32_t t1=h+s1+choose+k[i]+w[i];
        const uint32_t s0=templateTarShaRotate(a,2)^templateTarShaRotate(a,13)^templateTarShaRotate(a,22);
        const uint32_t majority=(a&b)^(a&c)^(b&c);
        const uint32_t t2=s0+majority;
        h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
    }
    context.state[0]+=a;context.state[1]+=b;context.state[2]+=c;context.state[3]+=d;
    context.state[4]+=e;context.state[5]+=f;context.state[6]+=g;context.state[7]+=h;
}

inline void templateTarShaInit(TemplateTarSha256& context)
{
    static const uint32_t initial[8]={
        0x6a09e667UL,0xbb67ae85UL,0x3c6ef372UL,0xa54ff53aUL,
        0x510e527fUL,0x9b05688cUL,0x1f83d9abUL,0x5be0cd19UL
    };
    memcpy(context.state,initial,sizeof(initial));
    context.bitLength=0;context.blockLength=0;
}

inline void templateTarShaUpdate(TemplateTarSha256& context,const uint8_t* data,size_t length)
{
    if(data==nullptr)return;
    context.bitLength+=static_cast<uint64_t>(length)*8ULL;
    while(length){
        const size_t available=64-context.blockLength;
        const size_t count=length<available?length:available;
        memcpy(context.block+context.blockLength,data,count);
        context.blockLength+=count;data+=count;length-=count;
        if(context.blockLength==64){templateTarShaTransform(context,context.block);context.blockLength=0;}
    }
}

inline void templateTarShaFinal(TemplateTarSha256& context,uint8_t digest[32])
{
    const uint64_t bits=context.bitLength;
    size_t used=context.blockLength;
    context.block[used++]=0x80;
    if(used>56){while(used<64)context.block[used++]=0;templateTarShaTransform(context,context.block);used=0;}
    while(used<56)context.block[used++]=0;
    for(uint8_t i=0;i<8;++i)context.block[63-i]=static_cast<uint8_t>(bits>>(i*8));
    templateTarShaTransform(context,context.block);
    for(uint8_t i=0;i<8;++i){
        digest[i*4]=static_cast<uint8_t>(context.state[i]>>24);
        digest[i*4+1]=static_cast<uint8_t>(context.state[i]>>16);
        digest[i*4+2]=static_cast<uint8_t>(context.state[i]>>8);
        digest[i*4+3]=static_cast<uint8_t>(context.state[i]);
    }
}

inline bool templateTarShaHexValid(const char* value)
{
    if(value==nullptr||strlen(value)!=64)return false;
    for(uint8_t i=0;i<64;++i)
        if(!((value[i]>='0'&&value[i]<='9')||(value[i]>='a'&&value[i]<='f')))return false;
    return true;
}

inline bool templateTarShaMember(TemplateTarReadAt readAt,void* context,
                                 const TemplateTarMember& member,
                                 char output[65],size_t maskOffset=SIZE_MAX)
{
    TemplateTarSha256 sha;templateTarShaInit(sha);
    size_t offset=0;
    while(offset<member.size){
        const size_t count=member.size-offset<sizeof(templateTarIoBuffer)
            ?member.size-offset:sizeof(templateTarIoBuffer);
        if(!templateTarRead(readAt,context,member.dataOffset+offset,templateTarIoBuffer,count))
            return false;
        if(maskOffset!=SIZE_MAX){
            for(size_t i=0;i<count;++i)
                if(offset+i>=maskOffset&&offset+i<maskOffset+64)templateTarIoBuffer[i]='0';
        }
        templateTarShaUpdate(sha,templateTarIoBuffer,count);
        offset+=count;
    }
    uint8_t digest[32];templateTarShaFinal(sha,digest);
    static const char hex[]="0123456789abcdef";
    for(uint8_t i=0;i<32;++i){output[i*2]=hex[digest[i]>>4];output[i*2+1]=hex[digest[i]&15];}
    output[64]='\0';return true;
}

inline bool templateTarValidateMemberDigests(TemplateTarReadAt readAt,void* context,
                                             const TemplateTarInfo& info)
{
    char actual[65];
    if(!templateTarShaMember(readAt,context,info.zpl,actual)||
       strcmp(actual,info.zplSha256)!=0)return false;
    if(!templateTarShaMember(readAt,context,info.png,actual)||
       strcmp(actual,info.pngSha256)!=0)return false;
    if(!templateTarShaMember(readAt,context,info.json,actual,info.jsonDigestOffset)||
       strcmp(actual,info.jsonSha256)!=0)return false;
    return true;
}

inline bool templateTarValidatePng(TemplateTarReadAt readAt, void* context,
                                   const TemplateTarMember& member,
                                   uint16_t width, uint16_t height)
{
    static const uint8_t signature[8] = {137,80,78,71,13,10,26,10};
    uint8_t header[33];
    if (member.size < sizeof(header) ||
        !templateTarRead(readAt, context, member.dataOffset, header, sizeof(header)) ||
        memcmp(header, signature, sizeof(signature)) != 0 ||
        templateTarReadBe32(header + 8) != 13 ||
        memcmp(header + 12, "IHDR", 4) != 0 ||
        templateTarReadBe32(header + 16) != width ||
        templateTarReadBe32(header + 20) != height ||
        header[24] != 8 || (header[25] != 2 && header[25] != 6) ||
        header[26] != 0 || header[27] != 0 || header[28] != 0)
        return false;

    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 12; i < 29; ++i) crc = templateTarCrcUpdate(crc, header[i]);
    crc ^= 0xFFFFFFFFUL;
    if (crc != templateTarReadBe32(header + 29)) return false;

    size_t offset = 33;
    bool haveImageData = false;
    bool haveEnd = false;
    while (offset < member.size) {
        uint8_t chunkHeader[8];
        if (member.size - offset < 12 ||
            !templateTarRead(readAt, context, member.dataOffset + offset,
                             chunkHeader, sizeof(chunkHeader)))
            return false;
        const uint32_t chunkLength = templateTarReadBe32(chunkHeader);
        const size_t chunkTotal = static_cast<size_t>(chunkLength) + 12;
        if (chunkTotal > member.size - offset) return false;
        const bool isData = memcmp(chunkHeader + 4, "IDAT", 4) == 0;
        const bool isEnd = memcmp(chunkHeader + 4, "IEND", 4) == 0;
        if (isData) haveImageData = true;
        if (isEnd && chunkLength != 0) return false;

        uint32_t chunkCrc = 0xFFFFFFFFUL;
        for (uint8_t i = 4; i < 8; ++i)
            chunkCrc = templateTarCrcUpdate(chunkCrc, chunkHeader[i]);
        size_t remaining = chunkLength;
        size_t dataOffset = offset + 8;
        while (remaining != 0) {
            size_t count = remaining < sizeof(templateTarIoBuffer)
                ? remaining : sizeof(templateTarIoBuffer);
            if (!templateTarRead(readAt, context, member.dataOffset + dataOffset,
                                 templateTarIoBuffer, count))
                return false;
            for (size_t i = 0; i < count; ++i)
                chunkCrc = templateTarCrcUpdate(chunkCrc, templateTarIoBuffer[i]);
            dataOffset += count;
            remaining -= count;
        }
        uint8_t crcBytes[4];
        if (!templateTarRead(readAt, context,
                member.dataOffset + offset + 8 + chunkLength, crcBytes, 4))
            return false;
        chunkCrc ^= 0xFFFFFFFFUL;
        if (chunkCrc != templateTarReadBe32(crcBytes)) return false;
        offset += chunkTotal;
        if (isEnd) {
            haveEnd = true;
            break;
        }
    }
    return haveImageData && haveEnd && offset == member.size;
}

// Minimal strict JSON cursor. Unknown properties are skipped without changing
// the original passport bytes stored by ScalePrinter.
struct TemplateTarJsonCursor {
    const char* current;
    const char* end;
};

inline void templateTarJsonWhitespace(TemplateTarJsonCursor& cursor)
{
    while (cursor.current < cursor.end &&
           (*cursor.current == ' ' || *cursor.current == '\t' ||
            *cursor.current == '\r' || *cursor.current == '\n'))
        ++cursor.current;
}

inline bool templateTarJsonHex4(TemplateTarJsonCursor& cursor,uint32_t& value)
{
    value=0;
    for(uint8_t i=0;i<4;++i){
        if(cursor.current>=cursor.end)return false;
        const char digit=*cursor.current++;
        uint8_t nibble=0;
        if(digit>='0'&&digit<='9')nibble=static_cast<uint8_t>(digit-'0');
        else if(digit>='a'&&digit<='f')nibble=static_cast<uint8_t>(digit-'a'+10);
        else if(digit>='A'&&digit<='F')nibble=static_cast<uint8_t>(digit-'A'+10);
        else return false;
        value=(value<<4)|nibble;
    }
    return true;
}

inline bool templateTarJsonAppendCodepoint(char* output,size_t capacity,size_t& used,uint32_t codepoint)
{
    uint8_t encoded[4];uint8_t count=0;
    if(codepoint==0)return false;
    if(codepoint<=0x7F)encoded[count++]=static_cast<uint8_t>(codepoint);
    else if(codepoint<=0x7FF){
        encoded[count++]=static_cast<uint8_t>(0xC0|(codepoint>>6));
        encoded[count++]=static_cast<uint8_t>(0x80|(codepoint&0x3F));
    }else if(codepoint<=0xFFFF){
        encoded[count++]=static_cast<uint8_t>(0xE0|(codepoint>>12));
        encoded[count++]=static_cast<uint8_t>(0x80|((codepoint>>6)&0x3F));
        encoded[count++]=static_cast<uint8_t>(0x80|(codepoint&0x3F));
    }else if(codepoint<=0x10FFFF){
        encoded[count++]=static_cast<uint8_t>(0xF0|(codepoint>>18));
        encoded[count++]=static_cast<uint8_t>(0x80|((codepoint>>12)&0x3F));
        encoded[count++]=static_cast<uint8_t>(0x80|((codepoint>>6)&0x3F));
        encoded[count++]=static_cast<uint8_t>(0x80|(codepoint&0x3F));
    }else return false;
    if(used+count>=capacity)return false;
    for(uint8_t i=0;i<count;++i)output[used++]=static_cast<char>(encoded[i]);
    return true;
}

inline bool templateTarJsonString(TemplateTarJsonCursor& cursor,
                                  char* output, size_t capacity)
{
    templateTarJsonWhitespace(cursor);
    if(cursor.current>=cursor.end||*cursor.current++!='"'||output==nullptr||capacity==0)
        return false;
    size_t used=0;
    while(cursor.current<cursor.end){
        uint32_t value=static_cast<unsigned char>(*cursor.current++);
        if(value=='"'){output[used]='\0';return true;}
        if(value=='\\'){
            if(cursor.current>=cursor.end)return false;
            const char escape=*cursor.current++;
            if(escape=='u'){
                if(!templateTarJsonHex4(cursor,value))return false;
                if(value>=0xD800&&value<=0xDBFF){
                    if(cursor.end-cursor.current<6||cursor.current[0]!='\\'||
                       cursor.current[1]!='u')return false;
                    cursor.current+=2;uint32_t low=0;
                    if(!templateTarJsonHex4(cursor,low)||low<0xDC00||low>0xDFFF)return false;
                    value=0x10000+((value-0xD800)<<10)+(low-0xDC00);
                }else if(value>=0xDC00&&value<=0xDFFF)return false;
                if(!templateTarJsonAppendCodepoint(output,capacity,used,value))return false;
                continue;
            }
            if(escape=='n')value='\n';
            else if(escape=='r')value='\r';
            else if(escape=='t')value='\t';
            else if(escape=='b')value='\b';
            else if(escape=='f')value='\f';
            else if(escape=='"'||escape=='\\'||escape=='/')value=static_cast<uint8_t>(escape);
            else return false;
        }
        if(value<0x20||used+1>=capacity)return false;
        output[used++]=static_cast<char>(value);
    }
    return false;
}

inline bool templateTarJsonSkipString(TemplateTarJsonCursor& cursor)
{
    templateTarJsonWhitespace(cursor);
    if(cursor.current>=cursor.end||*cursor.current++!='"')return false;
    bool escaped=false;
    while(cursor.current<cursor.end){
        const unsigned char value=static_cast<unsigned char>(*cursor.current++);
        if(escaped){
            if(value=='u'){
                for(uint8_t i=0;i<4;++i){
                    if(cursor.current>=cursor.end)return false;
                    const char digit=*cursor.current++;
                    if(!((digit>='0'&&digit<='9')||(digit>='a'&&digit<='f')||(digit>='A'&&digit<='F')))return false;
                }
            }else if(value!='n'&&value!='r'&&value!='t'&&value!='b'&&value!='f'&&value!='"'&&value!='\\'&&value!='/')return false;
            escaped=false;
        }else if(value=='\\')escaped=true;
        else if(value=='"')return true;
        else if(value<0x20)return false;
    }
    return false;
}

inline bool templateTarJsonSkipPrimitive(TemplateTarJsonCursor& cursor)
{
    const char* start=cursor.current;
    while(cursor.current<cursor.end&&*cursor.current!=','&&*cursor.current!='}'&&
          *cursor.current!=']'&&*cursor.current!=' '&&*cursor.current!='\r'&&
          *cursor.current!='\n'&&*cursor.current!='\t')++cursor.current;
    const size_t length=static_cast<size_t>(cursor.current-start);
    if(length==4&&memcmp(start,"true",4)==0)return true;
    if(length==5&&memcmp(start,"false",5)==0)return true;
    if(length==4&&memcmp(start,"null",4)==0)return true;
    if(length==0)return false;
    size_t i=0;
    if(start[i]=='-'){if(++i==length)return false;}
    if(start[i]=='0')++i;
    else{
        if(start[i]<'1'||start[i]>'9')return false;
        while(i<length&&start[i]>='0'&&start[i]<='9')++i;
    }
    if(i<length&&start[i]=='.'){
        ++i;const size_t digits=i;
        while(i<length&&start[i]>='0'&&start[i]<='9')++i;
        if(i==digits)return false;
    }
    if(i<length&&(start[i]=='e'||start[i]=='E')){
        ++i;if(i<length&&(start[i]=='+'||start[i]=='-'))++i;
        const size_t digits=i;
        while(i<length&&start[i]>='0'&&start[i]<='9')++i;
        if(i==digits)return false;
    }
    return i==length;
}

inline bool templateTarJsonSkipValue(TemplateTarJsonCursor& cursor, uint8_t depth = 0)
{
    templateTarJsonWhitespace(cursor);
    if (cursor.current >= cursor.end || depth >= 12) return false;
    const char first = *cursor.current;
    if (first == '"') return templateTarJsonSkipString(cursor);
    if (first == '{' || first == '[') {
        const char closing = first == '{' ? '}' : ']';
        ++cursor.current;
        templateTarJsonWhitespace(cursor);
        if (cursor.current < cursor.end && *cursor.current == closing) {
            ++cursor.current;
            return true;
        }
        while (cursor.current < cursor.end) {
            if (first == '{') {
                char key[64];
                if (!templateTarJsonString(cursor, key, sizeof(key))) return false;
                templateTarJsonWhitespace(cursor);
                if (cursor.current >= cursor.end || *cursor.current++ != ':')
                    return false;
            }
            if (!templateTarJsonSkipValue(cursor, depth + 1)) return false;
            templateTarJsonWhitespace(cursor);
            if (cursor.current >= cursor.end) return false;
            if (*cursor.current == closing) {
                ++cursor.current;
                return true;
            }
            if (*cursor.current++ != ',') return false;
            templateTarJsonWhitespace(cursor);
        }
        return false;
    }
    return templateTarJsonSkipPrimitive(cursor);
}

inline bool templateTarJsonFind(const char* object, const char* end,
                                 const char* wanted, TemplateTarJsonCursor& value)
{
    TemplateTarJsonCursor cursor = {object, end};
    templateTarJsonWhitespace(cursor);
    if (cursor.current >= cursor.end || *cursor.current++ != '{') return false;
    bool found = false;
    while (cursor.current < cursor.end) {
        templateTarJsonWhitespace(cursor);
        if (cursor.current < cursor.end && *cursor.current == '}') {
            ++cursor.current;
            return found;
        }
        char key[64];
        if (!templateTarJsonString(cursor, key, sizeof(key))) return false;
        templateTarJsonWhitespace(cursor);
        if (cursor.current >= cursor.end || *cursor.current++ != ':') return false;
        templateTarJsonWhitespace(cursor);
        TemplateTarJsonCursor candidate = cursor;
        if (strcmp(key, wanted) == 0) {
            if (found) return false;
            found = true;
            value = candidate;
        }
        if (!templateTarJsonSkipValue(cursor)) return false;
        if (found && strcmp(key, wanted) == 0) value.end = cursor.current;
        templateTarJsonWhitespace(cursor);
        if (cursor.current >= cursor.end) return false;
        if (*cursor.current == '}') {
            ++cursor.current;
            return found;
        }
        if (*cursor.current++ != ',') return false;
    }
    return false;
}

inline bool templateTarJsonGetString(const char* object, const char* end,
                                     const char* key, char* output,
                                     size_t capacity, bool required = true)
{
    TemplateTarJsonCursor value = {};
    if (!templateTarJsonFind(object, end, key, value)) {
        if (required && output != nullptr && capacity) output[0] = '\0';
        return !required;
    }
    return templateTarJsonString(value, output, capacity) &&
           (value.current == value.end);
}

inline bool templateTarJsonGetInteger(const char* object, const char* end,
                                      const char* key, int32_t& output)
{
    TemplateTarJsonCursor value = {};
    if (!templateTarJsonFind(object, end, key, value)) return false;
    templateTarJsonWhitespace(value);
    const char* start = value.current;
    if (value.current < value.end && *value.current == '-') ++value.current;
    if (value.current >= value.end || *value.current < '0' || *value.current > '9')
        return false;
    while (value.current < value.end && *value.current >= '0' &&
           *value.current <= '9') ++value.current;
    if (value.current != value.end) return false;
    char number[16];
    const size_t length = static_cast<size_t>(value.current - start);
    if (length == 0 || length >= sizeof(number)) return false;
    memcpy(number, start, length);
    number[length] = '\0';
    output = static_cast<int32_t>(strtol(number, nullptr, 10));
    return true;
}

inline bool templateTarJsonGetBool(const char* object, const char* end,
                                   const char* key, bool& output)
{
    TemplateTarJsonCursor value = {};
    if (!templateTarJsonFind(object, end, key, value)) return false;
    templateTarJsonWhitespace(value);
    if (value.end - value.current == 4 &&
        memcmp(value.current, "true", 4) == 0) { output = true; return true; }
    if (value.end - value.current == 5 &&
        memcmp(value.current, "false", 5) == 0) { output = false; return true; }
    return false;
}

inline bool templateTarJsonObjectRange(TemplateTarJsonCursor value,
                                      const char*& start, const char*& end)
{
    templateTarJsonWhitespace(value);
    if (value.current >= value.end || *value.current != '{') return false;
    start = value.current;
    if (!templateTarJsonSkipValue(value)) return false;
    end = value.current;
    return true;
}

inline bool templateTarValidateFieldArray(TemplateTarJsonCursor value)
{
    static const char* ids[6] = {"FN1","FN2","FN3","FN4","FN5","FN6"};
    static const char* types[6] = {"text","weight","text","price","sum","ean13"};
    static const bool required[6] = {true,true,false,true,true,true};
    bool seen[6] = {false,false,false,false,false,false};
    templateTarJsonWhitespace(value);
    if (value.current >= value.end || *value.current++ != '[') return false;
    uint8_t count = 0;
    while (value.current < value.end) {
        templateTarJsonWhitespace(value);
        if (*value.current == ']') { ++value.current; break; }
        const char* start = nullptr; const char* end = nullptr;
        if (!templateTarJsonObjectRange(value, start, end)) return false;
        char id[8], type[16], name[64]; bool isRequired = false;
        if (!templateTarJsonGetString(start,end,"id",id,sizeof(id)) ||
            !templateTarJsonGetString(start,end,"type",type,sizeof(type)) ||
            !templateTarJsonGetString(start,end,"name",name,sizeof(name)) ||
            !name[0] ||
            !templateTarJsonGetBool(start,end,"required",isRequired))
            return false;
        int index = -1;
        for (uint8_t i=0;i<6;++i) if (strcmp(id,ids[i])==0) index=i;
        if (index < 0 || seen[index] || strcmp(type,types[index])!=0 ||
            isRequired != required[index]) return false;
        seen[index]=true; ++count;
        value.current=end;
        templateTarJsonWhitespace(value);
        if (value.current<value.end && *value.current==',') ++value.current;
        else if (value.current<value.end && *value.current!=']') return false;
    }
    if (count!=6) return false;
    for(bool item:seen) if(!item) return false;
    return true;
}

inline bool templateTarValidateObjects(TemplateTarJsonCursor value,TemplateTarInfo& info)
{
    info.productNeedsTbn=false;info.workingNeedsTbn=false;info.hasBarcode=false;
    templateTarJsonWhitespace(value);
    if (value.current >= value.end || *value.current++ != '[') return false;
    memset(templateTarObjectIds, 0, sizeof(templateTarObjectIds));
    bool fields[6] = {false,false,false,false,false,false};
    uint8_t count = 0;
    while (value.current < value.end) {
        templateTarJsonWhitespace(value);
        if (*value.current == ']') { ++value.current; break; }
        if (count >= TEMPLATE_TAR_MAX_OBJECTS) return false;
        const char* start = nullptr; const char* end = nullptr;
        if (!templateTarJsonObjectRange(value, start, end)) return false;
        char id[24], form[24], type[16], fn[8] = {}, name[128];
        int32_t x=0,y=0,w=0,h=0,font=0,module=0,thickness=0; bool multiline=false;
        if (!templateTarJsonGetString(start,end,"id",id,sizeof(id)) ||
            !templateTarJsonGetString(start,end,"name",name,sizeof(name)) ||
            !name[0] ||
            !templateTarJsonGetString(start,end,"form",form,sizeof(form)) ||
            !templateTarJsonGetString(start,end,"type",type,sizeof(type)) ||
            !templateTarJsonGetInteger(start,end,"x",x) ||
            !templateTarJsonGetInteger(start,end,"y",y) ||
            !templateTarJsonGetInteger(start,end,"w",w) ||
            !templateTarJsonGetInteger(start,end,"h",h) ||
            x<0 || y<0 || w<=0 || h<=0 || x>info.widthDots || y>info.heightDots ||
            w>info.widthDots || h>info.heightDots ||
            x>static_cast<int32_t>(info.widthDots)-w ||
            y>static_cast<int32_t>(info.heightDots)-h)
            return false;
        for(uint8_t i=0;i<count;++i)
            if(strcmp(templateTarObjectIds[i],id)==0) return false;
        memcpy(templateTarObjectIds[count],id,strlen(id)+1);
        if (strcmp(type,"text")==0) {
            if (!templateTarJsonGetString(start,end,"fn",fn,sizeof(fn)) ||
                !templateTarJsonGetInteger(start,end,"font",font) ||
                !templateTarJsonGetBool(start,end,"multiline",multiline) ||
                font<=0 || font>200) return false;
            if(strcmp(form,"PRODUCT_NAME")==0&&multiline)info.productNeedsTbn=true;
            if(strcmp(form,"WORKING")==0&&multiline)info.workingNeedsTbn=true;
        } else if (strcmp(type,"barcode")==0) {
            if (!templateTarJsonGetString(start,end,"fn",fn,sizeof(fn)) ||
                !templateTarJsonGetInteger(start,end,"module",module) ||
                module<1 || module>4) return false;
            info.hasBarcode=true;
        } else if (strcmp(type,"line-h")==0 || strcmp(type,"line-v")==0) {
            if (!templateTarJsonGetInteger(start,end,"thickness",thickness) ||
                thickness<1 || thickness>20 || form[0]==0) return false;
        } else return false;

        if (strcmp(form,"PRODUCT_NAME")==0) {
            if (strcmp(type,"text")!=0 || strcmp(fn,"FN1")!=0 || fields[0])
                return false;
            fields[0]=true;
        } else if (strcmp(form,"WORKING")==0) {
            if (fn[0]) {
                if (strcmp(fn,"FN2")==0) {if(fields[1]||strcmp(type,"text")!=0)return false;fields[1]=true;}
                else if (strcmp(fn,"FN3")==0) {if(fields[2]||strcmp(type,"text")!=0)return false;fields[2]=true;}
                else if (strcmp(fn,"FN4")==0) {if(fields[3]||strcmp(type,"text")!=0)return false;fields[3]=true;}
                else if (strcmp(fn,"FN5")==0) {if(fields[4]||strcmp(type,"text")!=0)return false;fields[4]=true;}
                else if (strcmp(fn,"FN6")==0) {if(fields[5]||strcmp(type,"barcode")!=0)return false;fields[5]=true;}
                else return false;
            } else if (strcmp(type,"text")==0 || strcmp(type,"barcode")==0) return false;
        } else return false;
        ++count;
        value.current=end;
        templateTarJsonWhitespace(value);
        if (value.current<value.end && *value.current==',') ++value.current;
        else if (value.current<value.end && *value.current!=']') return false;
    }
    for(bool field:fields) if(!field) return false;
    return count>=6;
}

inline bool templateTarValidUtf8(const uint8_t* bytes,size_t length)
{
    size_t i=0;
    while(i<length){
        const uint8_t c=bytes[i++];
        if(c<=0x7F)continue;
        if(c>=0xC2&&c<=0xDF){
            if(i>=length||(bytes[i]&0xC0)!=0x80)return false;
            ++i;
            continue;
        }
        if(c>=0xE0&&c<=0xEF){
            if(i+1>=length)return false;
            const uint8_t a=bytes[i],b=bytes[i+1];
            if((a&0xC0)!=0x80||(b&0xC0)!=0x80||
               (c==0xE0&&a<0xA0)||(c==0xED&&a>=0xA0))return false;
            i+=2;continue;
        }
        if(c>=0xF0&&c<=0xF4){
            if(i+2>=length)return false;
            const uint8_t a=bytes[i],b=bytes[i+1],d=bytes[i+2];
            if((a&0xC0)!=0x80||(b&0xC0)!=0x80||(d&0xC0)!=0x80||
               (c==0xF0&&a<0x90)||(c==0xF4&&a>=0x90))return false;
            i+=3;continue;
        }
        return false;
    }
    return true;
}

inline bool templateTarValidateJson(const uint8_t* bytes, size_t length,
                                    TemplateTarInfo& info)
{
    if (bytes==nullptr || length==0 || length>TEMPLATE_TAR_MAX_JSON_BYTES)
        return false;
    for(size_t i=0;i<length;++i) if(bytes[i]==0) return false;
    if(!templateTarValidUtf8(bytes,length))return false;
    if(bytes!=reinterpret_cast<const uint8_t*>(templateTarValidationBuffer))
        memcpy(templateTarValidationBuffer,bytes,length);
    templateTarValidationBuffer[length]='\0';
    const char* root=templateTarValidationBuffer;
    const char* rootEnd=root+length;
    TemplateTarJsonCursor complete={root,rootEnd};
    if(!templateTarJsonSkipValue(complete))return false;
    templateTarJsonWhitespace(complete);
    if(complete.current!=complete.end)return false;
    TemplateTarJsonCursor value={};
    char format[32],algorithm[16]; int32_t packageVersion=0,projectSchemaVersion=0;
    if(!templateTarJsonGetString(root,rootEnd,"format",format,sizeof(format)) ||
       strcmp(format,"label-template")!=0 ||
       !templateTarJsonGetInteger(root,rootEnd,"package_format_version",packageVersion) ||
       packageVersion!=1 ||
       !templateTarJsonGetInteger(root,rootEnd,"project_schema_version",projectSchemaVersion) ||
       projectSchemaVersion<1)
        return false;
    info.projectSchemaVersion=static_cast<uint16_t>(projectSchemaVersion>65535?65535:projectSchemaVersion);
    const char *metadata=nullptr,*metadataEnd=nullptr,*size=nullptr,*sizeEnd=nullptr;
    const char *editor=nullptr,*editorEnd=nullptr,*integrity=nullptr,*integrityEnd=nullptr;
    if(!templateTarJsonFind(root,rootEnd,"metadata",value) ||
       !templateTarJsonObjectRange(value,metadata,metadataEnd) ||
       !templateTarJsonFind(root,rootEnd,"size",value) ||
       !templateTarJsonObjectRange(value,size,sizeEnd) ||
       !templateTarJsonFind(root,rootEnd,"editor",value) ||
       !templateTarJsonObjectRange(value,editor,editorEnd) ||
       !templateTarJsonFind(root,rootEnd,"integrity",value) ||
       !templateTarJsonObjectRange(value,integrity,integrityEnd))
        return false;
    if(!templateTarJsonGetString(integrity,integrityEnd,"algorithm",algorithm,sizeof(algorithm)) ||
       strcmp(algorithm,"sha256")!=0 ||
       !templateTarJsonGetString(integrity,integrityEnd,"zpl",info.zplSha256,sizeof(info.zplSha256)) ||
       !templateTarJsonGetString(integrity,integrityEnd,"png",info.pngSha256,sizeof(info.pngSha256)) ||
       !templateTarJsonGetString(integrity,integrityEnd,"json",info.jsonSha256,sizeof(info.jsonSha256)) ||
       !templateTarShaHexValid(info.zplSha256) ||
       !templateTarShaHexValid(info.pngSha256) ||
       !templateTarShaHexValid(info.jsonSha256) ||
       !templateTarJsonFind(integrity,integrityEnd,"json",value))
        return false;
    templateTarJsonWhitespace(value);
    if(value.current>=value.end||*value.current!='"'||value.end-value.current!=66||
       value.current[65]!='"')return false;
    info.jsonDigestOffset=static_cast<size_t>(value.current+1-root);
    if(!templateTarJsonGetString(metadata,metadataEnd,"name",info.id,sizeof(info.id)) ||
       !templateTarJsonGetString(metadata,metadataEnd,"display_name",info.displayName,sizeof(info.displayName)) ||
       !templateTarJsonGetString(metadata,metadataEnd,"description",info.description,sizeof(info.description)))
        return false;
    if(!info.id[0] || strlen(info.id)>47 || !info.displayName[0]) return false;
    for(const char* p=info.id;*p;++p)
        if(!((*p>='A'&&*p<='Z')||(*p>='a'&&*p<='z')||
             (*p>='0'&&*p<='9')||*p=='_'||*p=='-')) return false;
    int32_t widthMm=0,heightMm=0,dpi=0,widthDots=0,heightDots=0;
    if(!templateTarJsonGetInteger(size,sizeEnd,"width_mm",widthMm) ||
       !templateTarJsonGetInteger(size,sizeEnd,"height_mm",heightMm) ||
       !templateTarJsonGetInteger(size,sizeEnd,"dpi",dpi) ||
       !templateTarJsonGetInteger(size,sizeEnd,"width_dots",widthDots) ||
       !templateTarJsonGetInteger(size,sizeEnd,"height_dots",heightDots) ||
       widthMm<=0||heightMm<=0||dpi<=0||widthDots<=0||heightDots<=0||
       widthMm>999||heightMm>999||dpi>999||widthDots>9999||heightDots>9999)
        return false;
    const uint32_t expectedWidthDots=(static_cast<uint32_t>(widthMm)*
        static_cast<uint32_t>(dpi)*10U+127U)/254U;
    const uint32_t expectedHeightDots=(static_cast<uint32_t>(heightMm)*
        static_cast<uint32_t>(dpi)*10U+127U)/254U;
    const uint32_t widthDifference=widthDots>static_cast<int32_t>(expectedWidthDots)
        ?static_cast<uint32_t>(widthDots)-expectedWidthDots
        :expectedWidthDots-static_cast<uint32_t>(widthDots);
    const uint32_t heightDifference=heightDots>static_cast<int32_t>(expectedHeightDots)
        ?static_cast<uint32_t>(heightDots)-expectedHeightDots
        :expectedHeightDots-static_cast<uint32_t>(heightDots);
    if(widthDifference>1U||heightDifference>1U)return false;
    info.widthMm=static_cast<uint16_t>(widthMm);
    info.heightMm=static_cast<uint16_t>(heightMm);
    info.dpi=static_cast<uint16_t>(dpi);
    info.widthDots=static_cast<uint16_t>(widthDots);
    info.heightDots=static_cast<uint16_t>(heightDots);
    if(!templateTarJsonFind(root,rootEnd,"fields",value) ||
       !templateTarValidateFieldArray(value)) return false;
    int32_t editorVersion=0; char encoding[16];
    if(!templateTarJsonGetInteger(editor,editorEnd,"version",editorVersion) ||
       editorVersion!=1 ||
       !templateTarJsonGetString(editor,editorEnd,"encoding",encoding,sizeof(encoding)) ||
       strcmp(encoding,"^CI33")!=0 ||
       !templateTarJsonFind(editor,editorEnd,"objects",value) ||
       !templateTarValidateObjects(value,info))
        return false;
    return true;
}

inline bool templateTarParseOctal(const uint8_t* field, size_t length,
                                  size_t& value)
{
    value=0; size_t index=0;
    while(index<length && (field[index]==' '||field[index]==0)) ++index;
    bool digit=false;
    for(;index<length && field[index]!=0 && field[index]!=' ';++index){
        if(field[index]<'0'||field[index]>'7') return false;
        digit=true;
        if(value>(SIZE_MAX>>3)) return false;
        value=(value<<3)+static_cast<size_t>(field[index]-'0');
    }
    return digit;
}

inline bool templateTarHeaderName(const uint8_t* header, char* output,
                                  size_t capacity)
{
    if(capacity==0) return false;
    size_t length=0;
    while(length<100 && header[length]!=0) ++length;
    if(length==0 || length>=capacity) return false;
    if(header[345]!=0) return false; // No ustar prefix: root files only.
    for(size_t i=0;i<length;++i)
        if(header[i]=='/'||header[i]=='\\'||header[i]<0x20) return false;
    memcpy(output,header,length); output[length]='\0';
    return true;
}

inline bool templateTarValidateHeader(const uint8_t* header, char* name,
                                      size_t nameCapacity, size_t& size)
{
    if(memcmp(header+257,"ustar",5)!=0 || header[262]!=0 ||
       header[263]!='0' || header[264]!='0' ||
       !(header[156]==0||header[156]=='0') ||
       !templateTarHeaderName(header,name,nameCapacity) ||
       !templateTarParseOctal(header+124,12,size))
        return false;
    size_t expected=0;
    if(!templateTarParseOctal(header+148,8,expected)) return false;
    size_t actual=0;
    for(size_t i=0;i<512;++i)
        actual += (i>=148&&i<156)?32:header[i];
    return actual==expected;
}

inline bool templateTarCheckZeroRange(TemplateTarReadAt readAt, void* context,
                                      size_t offset, size_t length)
{
    while(length){
        size_t count=length<sizeof(templateTarIoBuffer)?length:sizeof(templateTarIoBuffer);
        if(!templateTarRead(readAt,context,offset,templateTarIoBuffer,count))return false;
        for(size_t i=0;i<count;++i)if(templateTarIoBuffer[i]!=0)return false;
        offset+=count;length-=count;
    }
    return true;
}

inline bool templateTarValidateZpl(TemplateTarReadAt readAt, void* context,
                                   const TemplateTarMember& member,
                                   const TemplateTarInfo& info)
{
    if(member.size==0||member.size>=TEMPLATE_TAR_VALIDATION_CAPACITY)return false;
    if(!templateTarRead(readAt,context,member.dataOffset,
                        reinterpret_cast<uint8_t*>(templateTarValidationBuffer),member.size))
        return false;
    templateTarValidationBuffer[member.size]='\0';
    const char* product=strstr(templateTarValidationBuffer,"^DFE:PRODUCT_NAME.ZPL");
    const char* working=strstr(templateTarValidationBuffer,"^DFE:WORKING.ZPL");
    if(product==nullptr||working==nullptr||product>=working||
       strstr(product+1,"^DFE:PRODUCT_NAME.ZPL")!=nullptr||
       strstr(working+1,"^DFE:WORKING.ZPL")!=nullptr)
        return false;
    char* productEnd=const_cast<char*>(strstr(product,"^XZ"));
    const char* workingEnd=strstr(working,"^XZ");
    if(productEnd==nullptr||workingEnd==nullptr||productEnd>=working)return false;
    const char savedProductEnd=*productEnd;
    *productEnd='\0';
    const bool productFieldsValid=strstr(product,"^FN1")!=nullptr&&
        strstr(product,"^FN2")==nullptr&&strstr(product,"^FN3")==nullptr&&
        strstr(product,"^FN4")==nullptr&&strstr(product,"^FN5")==nullptr&&
        strstr(product,"^FN6")==nullptr;
    *productEnd=savedProductEnd;
    if(!productFieldsValid)return false;
    for(uint8_t i=2;i<=6;++i){
        char fn[8]; snprintf(fn,sizeof(fn),"^FN%u",static_cast<unsigned>(i));
        const char* found=strstr(working,fn);
        if(found==nullptr||found>=workingEnd)return false;
    }
    const char* fn1Working=strstr(working,"^FN1");
    if(fn1Working!=nullptr&&fn1Working<workingEnd)return false;
    const char* productHeader=templateTarValidationBuffer;
    const char* workingHeader=strstr(productEnd+3,"^XA");
    if(workingHeader==nullptr||workingHeader>=working)return false;
    char* productHeaderEnd=const_cast<char*>(product);
    char* workingHeaderEnd=const_cast<char*>(working);
    const char savedProductHeaderEnd=*productHeaderEnd;
    const char savedWorkingHeaderEnd=*workingHeaderEnd;
    *productHeaderEnd='\0';*workingHeaderEnd='\0';
    char pw[16],ll[16];
    snprintf(pw,sizeof(pw),"^PW%u",static_cast<unsigned>(info.widthDots));
    snprintf(ll,sizeof(ll),"^LL%u",static_cast<unsigned>(info.heightDots));
    const bool headersValid=strstr(productHeader,"^CI33")&&strstr(productHeader,pw)&&
        strstr(productHeader,ll)&&strstr(workingHeader,"^CI33")&&
        strstr(workingHeader,pw)&&strstr(workingHeader,ll);
    *productHeaderEnd=savedProductHeaderEnd;*workingHeaderEnd=savedWorkingHeaderEnd;
    return headersValid&&(!info.productNeedsTbn||strstr(product,"^TBN")!=nullptr)&&
           (!info.workingNeedsTbn||strstr(working,"^TBN")!=nullptr)&&
           (!info.hasBarcode||strstr(working,"^BEN")!=nullptr);
}

inline bool templateTarValidate(TemplateTarReadAt readAt, void* context,
                                size_t archiveSize, TemplateTarInfo& info)
{
    if(readAt==nullptr||archiveSize<5*512||
       archiveSize>TEMPLATE_TAR_MAX_ARCHIVE_BYTES)return false;
    TemplateTarMember members[3]={};
    const size_t limits[3]={TEMPLATE_TAR_MAX_ZPL_BYTES,
                            TEMPLATE_TAR_MAX_PNG_BYTES,
                            TEMPLATE_TAR_MAX_JSON_BYTES};
    const char* extensions[3]={".zpl",".png",".json"};
    size_t offset=0;
    for(uint8_t index=0;index<3;++index){
        uint8_t header[512];char name[64];size_t size=0;
        if(offset>archiveSize-512||
           !templateTarRead(readAt,context,offset,header,sizeof(header))||
           !templateTarValidateHeader(header,name,sizeof(name),size)||
           size==0||size>limits[index])return false;
        const size_t nameLength=strlen(name),extLength=strlen(extensions[index]);
        if(nameLength<=extLength||strcmp(name+nameLength-extLength,extensions[index])!=0)
            return false;
        if(index==0)members[index].dataOffset=offset+512;
        else members[index].dataOffset=offset+512;
        members[index].size=size;
        const size_t padded=(size+511)&~static_cast<size_t>(511);
        if(padded>archiveSize-(offset+512))return false;
        if(!templateTarCheckZeroRange(readAt,context,offset+512+size,padded-size))
            return false;
        offset+=512+padded;
    }
    if(archiveSize-offset!=1024||
       !templateTarCheckZeroRange(readAt,context,offset,1024))return false;
    info.zpl=members[0];info.png=members[1];info.json=members[2];

    if(info.json.size>=TEMPLATE_TAR_VALIDATION_CAPACITY||
       !templateTarRead(readAt,context,info.json.dataOffset,
           reinterpret_cast<uint8_t*>(templateTarValidationBuffer),info.json.size))
        return false;
    templateTarValidationBuffer[info.json.size]='\0';
    if(!templateTarValidateJson(reinterpret_cast<const uint8_t*>(templateTarValidationBuffer),
                                info.json.size,info))
        return false;
    char expected[64];
    const char* ext[3]={".zpl",".png",".json"};
    for(uint8_t i=0;i<3;++i){
        const int count=snprintf(expected,sizeof(expected),"%s%s",info.id,ext[i]);
        if(count<=0||static_cast<size_t>(count)>=sizeof(expected))return false;
        uint8_t header[512];char actual[64];size_t ignored=0;
        const size_t headerOffset=members[i].dataOffset-512;
        if(!templateTarRead(readAt,context,headerOffset,header,sizeof(header))||
           !templateTarValidateHeader(header,actual,sizeof(actual),ignored)||
           strcmp(actual,expected)!=0)return false;
    }
    return templateTarValidateMemberDigests(readAt,context,info)&&
           templateTarValidateZpl(readAt,context,info.zpl,info)&&
           templateTarValidatePng(readAt,context,info.png,
                                  info.widthDots,info.heightDots);
}

} // namespace scaleprinter
