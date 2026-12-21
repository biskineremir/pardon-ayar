#include "LightFrame.h"
#include "StripFrame.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace lamp;
static const Rgb off = {0, 0, 0};

static bool same(Rgb a, Rgb b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static void checkFrame(const Rgb* frame, unsigned count, Rgb expected) {
    for (unsigned i = 0; i < 64; ++i)
        assert(same(frame[i], i < count ? expected : off));
}

static void solidAndLimits() {
    LightConfig c = {{0, 255, 0}, 37, 125, 32, 0, 5, 0, 0};
    Rgb frame[65] = {};
    frame[64] = {1, 2, 3};
    const uint8_t counts[] = {255, 64, 32, 16, 8, 1, 0};
    for (uint8_t n : counts) {
        c.count = n;
        render(frame, c, Mode::Normal, UINT32_MAX);
        checkFrame(frame, n, {0, 37, 0});
        assert(same(frame[64], {1, 2, 3}));
    }
    c = {{19, 128, 255}, 255, 125, 32, 255, 0, 0, 0};
    render(frame, c, Mode::Normal, 0);
    checkFrame(frame, 32, c.color);
    c.brightness = 0;
    for (c.effect = 0; c.effect <= 6; ++c.effect) {
        render(frame, c, Mode::Normal, 1700);
        checkFrame(frame, 0, off);
        render(frame, c, Mode::Call, 1700);
        checkFrame(frame, 32, {125, 0, 0});
        render(frame, c, Mode::Charging, 1700);
        checkFrame(frame, 32, {0, 24, 0});
        render(frame, c, Mode::Find, 0);
        checkFrame(frame, 32, {0, 0, 16});
        render(frame, c, Mode::Sleep, 0);
        checkFrame(frame, 0, off);
    }
}

static void orientations() {
    LightConfig c = {{0, 255, 0}, 255, 42, 32, 2, 5, 0, 0};
    Rgb test[64], gradient[64], flow[64], reference[64];
    c.effect = 5;
    render(reference, c, Mode::Normal, 0);
    for (c.layout = 0; c.layout <= 2; ++c.layout) {
        c.effect = 2;
        render(test, c, Mode::LayoutTest, 0);
        render(gradient, c, Mode::Normal, 0);
        c.effect = 5;
        render(flow, c, Mode::Normal, 0);
        for (unsigned i = 0; i < 32; ++i) {
            const bool down = c.layout == 2 || (c.layout == 1 && i % 16 >= 8);
            const unsigned y = down ? 7 - i % 8 : i % 8;
            assert(same(test[i], y == 0 ? Rgb{0, 48, 0} : y == 7 ? Rgb{48, 0, 0} : off));
            assert(gradient[i].g == 68 + y * 23 && gradient[i].r == 255);
            assert(same(flow[i], reference[y]));
        }
    }
}

static void perBarDirections() {
    LightConfig c = {{0, 255, 0}, 25, 42, 32, 0, 5, 3, 0};
    Rgb test[64], flow[64], solid[64];
    for (unsigned mask = 0; mask <= 255; ++mask) {
        c.reversed = uint8_t(mask);
        for (unsigned n = 8; n <= 64; n += 8) {
            c.count = uint8_t(n);
            c.effect = 0;
            render(solid, c, Mode::Normal, 100);
            checkFrame(solid, n, {0, 25, 0});
            render(test, c, Mode::LayoutTest, 0);
            c.effect = 5;
            render(flow, c, Mode::Normal, 0);
            for (unsigned b = 0; b < n / 8; ++b) {
                const bool flipped = (mask & (1u << b)) != 0;
                const int lower = 8*b + (flipped ? 7 : 0);
                const int upper = 8*b + (flipped ? 0 : 7);
                assert(same(test[lower], {0, 48, 0}));
                assert(same(test[upper], {48, 0, 0}));
                for (int y = 0; y < 8; ++y) {
                    const int index = lower + (flipped ? -y : y);
                    const int ref = (mask & 1u) ? 7-y : y;
                    assert(same(flow[index], flow[ref]));
                }
            }
        }
    }
}

static void animation() {
    LightConfig c = {{0, 255, 0}, 255, 42, 16, 0, 1, 0, 0};
    Rgb a[64], b[64];
    for (c.effect = 1; c.effect <= 6; ++c.effect) {
        if (c.effect == 2) continue;
        render(a, c, Mode::Normal, 0);
        const bool randomEffect = c.effect == 1 || c.effect == 6;
        render(b, c, Mode::Normal, randomEffect ? 512 : 8192);
        bool changed = false;
        for (unsigned i = 0; i < 16; ++i) {
            assert(a[i].r == 0 && a[i].b == 0);
            changed |= !same(a[i], b[i]);
            if (c.effect == 1 || c.effect == 3) assert(same(b[0], b[i]));
        }
        assert(changed);
        if (c.effect == 4) assert(a[8].g > a[0].g);
        if (c.effect == 5) assert(a[4].g > a[0].g && b[4].g < b[0].g);
    }
}

static void softLight() {
    LightConfig c = {{0, 200, 0}, 255, 96, 32, 0, 5, 3, 9};
    Rgb pixels[64], original[64];
    for (unsigned i = 0; i < 64; ++i)
        original[i] = pixels[i] = {uint8_t(i), uint8_t(255-i), uint8_t(i*3)};
    soften(pixels, c, 0);
    for (unsigned i = 0; i < 64; ++i) assert(same(original[i], pixels[i]));

    render(pixels, c, Mode::Normal, 0);
    soften(pixels, c, 100);
    for (unsigned i = 0; i < c.count; ++i) {
        assert(!pixels[i].r && !pixels[i].b);
        if (i % 8 == 0 || i % 8 == 7) assert(same(pixels[i], c.color));
        if (i % 8 == 3 || i % 8 == 4) assert(pixels[i].g && pixels[i].g < c.color.g);
    }
    for (unsigned i = c.count; i < 64; ++i) assert(same(pixels[i], off));

    // İlk çubuktaki mavi şerit komşuların aynı fiziksel yüksekliğine yayılsın.
    // Her kablo yönünde fiziksel sonuç, düz dizilimdeki örnekle eşleşmeli.
    Rgb reference[64] = {};
    for (unsigned mask = 0; mask < 16; ++mask) {
        c.reversed = uint8_t(mask);
        const auto index = [mask](unsigned bar, unsigned y) {
            return bar*8 + ((mask & (1u << bar)) ? 7-y : y);
        };
        for (Rgb& p : pixels) p = off;
        for (unsigned y = 0; y < 3; ++y) pixels[index(0, y)] = {0, 0, 240};
        soften(pixels, c, 100);
        const unsigned peak = pixels[index(0, 1)].b;
        assert(peak > 0 && peak < 240);
        assert(pixels[index(1, 1)].b || pixels[index(3, 1)].b);
        for (unsigned bar = 0; bar < 4; ++bar) {
            for (unsigned y = 0; y < 8; ++y) {
                const Rgb p = pixels[index(bar, y)];
                assert(!p.r && !p.g);
                if (!mask) reference[bar*8 + y] = p;
                else assert(same(p, reference[bar*8 + y]));
            }
        }
    }
}

static uint8_t decode(const uint8_t* bytes) {
    const uint32_t bits = (unsigned(bytes[0])<<16) | (unsigned(bytes[1])<<8) | bytes[2];
    uint8_t value = 0;
    for (int i=21; i>=0; i-=3) {
        unsigned symbol=(bits>>i)&7;
        assert(symbol == 4 || symbol == 6);
        value = uint8_t((value<<1) | (symbol==6));
    }
    return value;
}

static void sceneBrightness() {
    LightConfig c = {{0, 255, 0}, 255, 96, 32, 0, 5, 3, 9};
    assert(sceneLevel(c) == 96);
    c.count = 8;
    for (unsigned v = 0; v <= 255; ++v) {
        c.brightness = uint8_t(v);
        assert(sceneLevel(c) == v);
    }

    // Degrade kendi renklerini kullanır. Siyah seçili olsa da limit çalışmalı.
    c.count = 32;
    c.color = off;
    c.effect = 2;
    const uint8_t levels[] = {0, 64, 128, 255};
    unsigned previous = 0, previousSum = 0;
    for (uint8_t v : levels) {
        c.brightness = v;
        LightConfig actual = c;
        actual.brightness = sceneLevel(c);
        if (!v) assert(actual.brightness == 0);
        else assert(actual.brightness > previous && actual.brightness < v);
        previous = actual.brightness;

        Rgb pixels[64];
        uint8_t bytes[kFrameSize];
        render(pixels, actual, Mode::Normal, 0);
        assert(encode(pixels, c.count, bytes) > 0);
        unsigned sum = 0;
        for (unsigned i = 0; i < c.count; ++i) {
            const uint8_t* p = bytes + kResetBytes + 9*i;
            sum += decode(p) + decode(p+3) + decode(p+6);
        }
        assert(sum <= 32u * 96u);
        assert(v ? sum > previousSum : sum == 0);
        previousSum = sum;
    }
}

static void stripBytes() {
    uint8_t bytes[kFrameSize];
    LightConfig c = {{0,255,0},37,96,32,0,5,0,0};
    Rgb pixels[64];
    render(pixels,c,Mode::Normal,200);
    const size_t n=encode(pixels,32,bytes);
    assert(n == 2*kResetBytes + 32*24*3/8);
    for (unsigned i=0; i<kResetBytes; ++i) assert(!bytes[i] && !bytes[n-i-1]);
    for (unsigned i=0; i<32; ++i) {
        const uint8_t* p = bytes+kResetBytes+i*9;
        assert(decode(p)==37 && decode(p+3)==0 && decode(p+6)==0);
    }
    pixels[15]={21,32,43};
    pixels[16]={44,12,9};
    encode(pixels,32,bytes);
    for (unsigned i=15; i<=16; ++i) {
        const uint8_t* p = bytes+kResetBytes+i*9;
        assert(decode(p)==pixels[i].g && decode(p+3)==pixels[i].r && decode(p+6)==pixels[i].b);
    }
    assert(encode(pixels,65,bytes)==0);
    assert(encode(pixels,0,bytes)==0);
}

static void balanceFields() {
    BarBalance wb;
    char hex[BarBalance::hexLength+1];
    BarBalance::format(wb.gain,hex);
    assert(strcmp(hex,"646464646464646464646464646464646464646464646464")==0);
    for (unsigned v=0; v<=100; ++v) {
        for (unsigned i=0; i<24; ++i) wb.gain[i]=(v+i)%101;
        BarBalance::format(wb.gain,hex);
        BarBalance parsed;
        assert(strlen(hex)==48 && wb.valid() && parsed.parseGains(hex,48));
        assert(!memcmp(wb.gain,parsed.gain,sizeof(wb.gain)));
    }
    assert(!wb.parseGains(hex,47) && !wb.parseGains(hex,49));
    assert(wb.parseGains("5a6400646464646464646464646464646464646464646464",48));
    assert(wb.gain[0]==90 && wb.gain[1]==100 && wb.gain[2]==0);
    // Bozuk bir alan, önceki ayarlardan hiçbirini değiştirmemeli.
    const BarBalance saved=wb;
    for (unsigned i=0; i<24; ++i) {
        for (const char* bad : {"65","ff","-1","0z","0\0"}) {
            memset(hex,'0',48);
            memcpy(hex+i*2,bad,2);
            assert(!wb.parseGains(hex,48));
            assert(!memcmp(wb.gain,saved.gain,sizeof(wb.gain)));
        }
        wb.gain[i]=101;
        assert(!wb.valid());
        wb=saved;
    }

    char bt[BarBalance::tintLength+1];
    BarBalance::format(wb.blueToGreen,bt);
    assert(strcmp(bt,"0000000000000000")==0);
    assert(!wb.parseTint(bt,15) && !wb.parseTint(bt,17));
    for (unsigned v=0; v<=20; ++v) {
        for (unsigned i=0; i<8; ++i) wb.blueToGreen[i]=(v+i)%21;
        BarBalance::format(wb.blueToGreen,bt);
        BarBalance parsed;
        assert(strlen(bt)==16 && wb.valid() && parsed.parseTint(bt,16));
        assert(!memcmp(wb.blueToGreen,parsed.blueToGreen,8));
    }
    assert(wb.parseTint("140a000000000000",16));
    assert(wb.blueToGreen[0]==20 && wb.blueToGreen[1]==10);
    const BarBalance tint=wb;
    for (unsigned i=0; i<8; ++i) {
        for (const char* bad : {"15","ff","0x","-1"}) {
            memset(bt,'0',16);
            memcpy(bt+i*2,bad,2);
            assert(!wb.parseTint(bt,16) && !memcmp(&tint,&wb,sizeof(wb)));
        }
        wb.blueToGreen[i]=21;
        assert(!wb.valid());
        wb=tint;
    }
    assert(!memcmp(wb.gain,saved.gain,sizeof(wb.gain)));
}

static void perBarBalance() {
    LightConfig c={{255,233,210},255,72,32,0,10,3,9};
    Rgb reference[64], actual[64];
    uint8_t before[kFrameSize], after[kFrameSize];
    const BarBalance neutral;
    BarBalance wb;
    // Her çubuk için farklı RGB. Ters yön seçimi kablo sırasını değiştirmez.
    for (unsigned i=0; i<8; ++i) {
        wb.gain[3*i]=10*i;
        wb.gain[3*i+2]=100-10*i;
    }
    for (c.count=8; c.count<=64; c.count+=8) {
        for (c.effect=0; c.effect<=6; ++c.effect) {
            for (uint8_t diffusion : {0,60,100}) {
                LightConfig old=c;
                old.brightness=sceneLevel(c);
                render(reference,old,Mode::Normal,1337);
                soften(reference,old,diffusion);
                const size_t bytes=encode(reference,c.count,before);
                renderScene(actual,c,Mode::Normal,1337,diffusion,neutral,0);
                assert(encode(actual,c.count,after)==bytes && !memcmp(before,after,bytes));
                renderScene(actual,c,Mode::Normal,1337,diffusion,wb,0);
                assert(encode(actual,c.count,after)==bytes);
                for (unsigned i=0; i<c.count; ++i) {
                    const unsigned off=kResetBytes+i*9;
                    const uint8_t *a=before+off, *b=after+off;
                    const unsigned bar=i/8;
                    assert(decode(b)==decode(a));
                    assert(decode(b+3)==(decode(a+3)*bar+5)/10);
                    assert(decode(b+6)==(decode(a+6)*(10-bar)+5)/10);
                }
            }
        }
    }
    c.count=32;
    memset(wb.gain,0,sizeof(wb.gain));
    memset(wb.blueToGreen,20,sizeof(wb.blueToGreen));
    renderScene(actual,c,Mode::Normal,10,60,wb,0);
    checkFrame(actual,0,off);
    renderScene(actual,c,Mode::Normal,10,60,wb,kNeutralWhite);
    checkFrame(actual,32,{24,24,24});
    renderScene(actual,c,Mode::Normal,10,60,wb,kBalancedWhite);
    checkFrame(actual,0,off);
    for (unsigned b=0; b<4; ++b) {
        renderScene(actual,c,Mode::Normal,10,60,wb,b+1);
        for (unsigned i=0; i<64; ++i) assert(same(actual[i],i/8==b ? Rgb{0,0,32}:off));
    }
    for (Mode mode : {Mode::Call,Mode::Sleep,Mode::Charging,Mode::LayoutTest,Mode::Find}) {
        render(reference,c,mode,100);
        for (unsigned test=0; test<=12; ++test) {
            renderScene(actual,c,mode,100,100,wb,test);
            assert(!memcmp(reference,actual,sizeof(reference)));
        }
    }
}

static void blueTint() {
    LightConfig c={{0,0,255},255,96,32,0,5,3,9};
    Rgb before[64], after[64];
    BarBalance wb;
    wb.blueToGreen[2]=20;
    renderScene(before,c,Mode::Normal,0,60,wb,kRawBlue);
    checkFrame(before,32,{0,0,32});
    renderScene(after,c,Mode::Normal,0,60,wb,kBalancedBlue);
    for (unsigned i=0; i<64; ++i) assert(same(after[i],i/8==2 ? Rgb{0,6,26}:before[i]));
    // Aktarılan kısım hedef kanalın kazancından da geçer.
    wb.gain[7]=50;
    renderScene(after,c,Mode::Normal,0,0,wb,kBalancedBlue);
    assert(same(after[16],{0,3,26}));
    wb.gain[7]=100;
    renderScene(after,c,Mode::Normal,0,0,wb,kBalancedWhite);
    assert(same(after[16],{24,29,19}));
    c.count=8;
    c.color={0,252,100};
    wb.blueToGreen[0]=20;
    renderScene(after,c,Mode::Normal,0,0,wb,0);
    checkFrame(after,8,{0,255,97});

    // Tek bir çubukta mavi ton kaydırma diğerlerini veya toplamı etkilemez.
    c.count=64;
    c.color={77,110,236};
    for (unsigned b=0; b<8; ++b) {
        wb=BarBalance{};
        for (c.effect=0; c.effect<=6; ++c.effect) {
            renderScene(before,c,Mode::Normal,3191,75,BarBalance{},0);
            for (unsigned t=0; t<=20; ++t) {
                wb.blueToGreen[b]=t;
                renderScene(after,c,Mode::Normal,3191,75,wb,0);
                for (unsigned i=0; i<64; ++i) {
                    const Rgb p=before[i], q=after[i];
                    const unsigned shift=i/8==b ? (p.b*t+50)/100 : 0;
                    assert(p.r==q.r && p.g+shift==q.g && q.b+shift==p.b);
                }
            }
        }
    }
}

static void pixelBalance() {
    BarBalance wb;
    char px[BarBalance::pixelLength+1];
    BarBalance::format(wb.pixel,px);
    assert(!strcmp(px,"00646464") && wb.valid());
    assert(wb.parsePixel("185a0064",8));
    assert(wb.pixel[0]==24 && wb.pixel[1]==90 && wb.pixel[2]==0 && wb.pixel[3]==100);
    const BarBalance saved=wb;
    for (const char* bad : {"", "185a006", "185a00646", "415a0064", "ff010203",
                             "18650000", "18006500", "18000065", "185A0064", "185-0064"}) {
        assert(!wb.parsePixel(bad,strlen(bad)));
        assert(!memcmp(wb.pixel,saved.pixel,4));
    }
    for (unsigned i=0;i<4;++i) {
        wb.pixel[i]=i ? 101 : 65;
        assert(!wb.valid());
        wb=saved;
    }
    for (const char* bad : {"", "0", "00", "01", "-1", "24 ", "1f", "33", "99", "123"})
        assert(!pixelTest(bad,strlen(bad),32));
    assert(!pixelTest("65",2,255));
    assert(pixelTest("24",2,24)==kPixelOffset+24 && !pixelTest("24",2,23));

    LightConfig c={{255,180,229},255,96,64,0,5,3,9};
    Rgb base[64], frame[64];
    for (unsigned address=1;address<=64;++address) {
        char number[3];
        snprintf(number,sizeof(number),"%u",address);
        const uint8_t test=pixelTest(number,strlen(number),c.count);
        assert(test==kPixelOffset+address);
        renderScene(frame,c,Mode::Normal,100,100,wb,test);
        for (unsigned i=0;i<64;++i)
            assert(same(frame[i],i+1==address ? Rgb{0,48,0}:off));
    }
    // 24. LED'in düzeltmesi önceki çubuk ve ton düzeltmelerinden sonra gelir.
    // Kısa zincirden 32 LED'e geri geçildiğinde aynı adres tekrar etkindir.
    wb.gain[6]=75; wb.gain[7]=85; wb.gain[8]=35;
    wb.blueToGreen[2]=15;
    assert(wb.parsePixel("00321400",8));
    BarBalance active=wb;
    for (unsigned address=1;address<=64;++address) {
        active.pixel[0]=address;
        for (uint8_t n : {16,24,32,64}) {
            c.count=n;
            for (c.effect=0;c.effect<=6;++c.effect) {
                for (uint8_t test : {0, int(kBalancedWhite), int(kBalancedBlue)}) {
                    renderScene(base,c,Mode::Normal,1357,60,wb,test);
                    renderScene(frame,c,Mode::Normal,1357,60,active,test);
                    for (unsigned i=0;i<64;++i) {
                        if (i+1!=address || address>n) assert(same(frame[i],base[i]));
                        else {
                            assert(frame[i].r==(base[i].r+1)/2);
                            assert(frame[i].g==(base[i].g+2)/5);
                            assert(frame[i].b==0);
                        }
                    }
                }
            }
        }
    }
    c.count=32;
    assert(active.parsePixel("18000000",8));
    for (uint8_t test : {int(kNeutralWhite),int(kRawBlue),3}) {
        renderScene(base,c,Mode::Normal,100,60,wb,test);
        renderScene(frame,c,Mode::Normal,100,60,active,test);
        assert(!memcmp(base,frame,sizeof(frame)));
    }
    for (Mode mode : {Mode::Call,Mode::Sleep,Mode::Charging,Mode::LayoutTest,Mode::Find}) {
        render(base,c,mode,100);
        renderScene(frame,c,mode,100,60,active,kPixelOffset+24);
        assert(!memcmp(base,frame,sizeof(frame)));
    }
}

static void ringLayouts() {
    // Düzen ve LED sayısı birlikte doğrulanır.
    assert(validLight(32, 3) && validLight(8, 0) && !validLight(12, 3));
    assert(validLight(12, kRingLayout) && validLight(24, kTwinRingLayout));
    assert(!validLight(28, kRingLayout) && !validLight(10, kRingLayout) && !validLight(12, 6));

    LightConfig c = {{255, 98, 17}, 200, 96, 12, 0, 5, kRingLayout, 0};
    Rgb frame[64];
    // Düz renk, mum ve nefes halkada da tüm LED'lerde aynıdır.
    for (uint8_t e : {0, 1, 3}) {
        c.effect = e;
        render(frame, c, Mode::Normal, 1234);
        for (unsigned i = 1; i < 12; ++i) assert(same(frame[i], frame[0]));
        for (unsigned i = 12; i < 64; ++i) assert(same(frame[i], off));
    }
    // Degrade çevrede kesintisiz: komşular arası fark küçük, ilk ve son LED de komşu.
    c.effect = 2;
    render(frame, c, Mode::Normal, 0);
    for (unsigned i = 0; i < 12; ++i) {
        const Rgb a = frame[i], b = frame[(i + 1) % 12];
        assert(a.b == 0 && (a.g > b.g ? a.g - b.g : b.g - a.g) <= 40);
    }
    // Dönen dalga halkada döner: zamanla bir LED'in konumu bir sonrakine geçer.
    c.effect = 4;
    Rgb later[64];
    render(frame, c, Mode::Normal, 0);
    // phase = now*speed/64. Bir LED adımı 256/12 faz birimi, 12 LED'de ~21,3.
    // 21,33 faz = 21,33*64/5 ms. Tamsayı açıyla tam 21 faz için 268,8 ms.
    const unsigned step = 256 / 12;
    render(later, c, Mode::Normal, step * 64 / 5);
    unsigned close = 0;
    for (unsigned i = 0; i < 12; ++i) {
        const Rgb a = frame[i], b = later[(i + 1) % 12];
        if ((a.r > b.r ? a.r - b.r : b.r - a.r) <= 12) ++close;
    }
    assert(close >= 10);
    // Dolaşan bant dar: LED'lerin çoğu taban ışığında, en az biri parlak.
    c.effect = 5;
    for (uint32_t t : {0u, 777u, 5000u}) {
        render(frame, c, Mode::Normal, t);
        unsigned dimCount = 0, bright = 0;
        const Rgb floor = detail::dim(detail::dim(c.color, c.brightness), 32);
        for (unsigned i = 0; i < 12; ++i) {
            if (same(frame[i], floor)) ++dimCount;
            if (frame[i].r > 150) ++bright;
        }
        assert(dimCount >= 6 && bright >= 1);
    }
    // Yön testi: ilk LED yeşil, çevrenin son LED'i kırmızı.
    render(frame, c, Mode::LayoutTest, 0);
    assert(same(frame[0], {0, 48, 0}) && same(frame[11], {48, 0, 0}));
    for (unsigned i = 1; i < 11; ++i) assert(same(frame[i], off));

    // İki eş halka aynı deseni yakar.
    c.layout = kTwinRingLayout;
    c.count = 24;
    for (uint8_t e : {2, 4, 5, 6}) {
        c.effect = e;
        render(frame, c, Mode::Normal, 999);
        for (unsigned i = 0; i < 12; ++i) assert(same(frame[i], frame[i + 12]));
    }
    // Tek 12'li halkada pırıltı, eş halkalardaki her halkayla aynı desendir.
    LightConfig single = c;
    single.layout = kRingLayout;
    single.count = 12;
    Rgb one[64];
    render(one, single, Mode::Normal, 999);
    for (unsigned i = 0; i < 12; ++i) assert(same(one[i], frame[i]));
    render(frame, c, Mode::LayoutTest, 0);
    assert(same(frame[0], {0, 48, 0}) && same(frame[12], {0, 48, 0}));
    assert(same(frame[11], {48, 0, 0}) && same(frame[23], {48, 0, 0}));

    // Yumuşatma ve yön maskesi halkada uygulanmaz.
    c = {{255, 98, 17}, 200, 96, 16, 4, 5, kRingLayout, 0xff};
    Rgb soft[64];
    render(frame, c, Mode::Normal, 300);
    memcpy(soft, frame, sizeof(frame));
    soften(soft, c, 100);
    assert(!memcmp(soft, frame, sizeof(frame)));
}

static void ringBalance() {
    LightConfig c = {{24, 24, 24}, 255, 96, 12, 0, 5, kRingLayout, 0};
    BarBalance wb;
    wb.gain[0] = 50;    // Grup 1 kırmızısı yarıya
    wb.gain[3] = 0;     // Grup 2 kullanılmamalı
    assert(balanceGroups(c) == 1);
    Rgb frame[64];
    renderScene(frame, c, Mode::Normal, 0, 0, wb, 0);
    for (unsigned i = 0; i < 12; ++i) assert(same(frame[i], {12, 24, 24}));
    // WB_BUL:1 halkanın tamamını mavi yakar.
    renderScene(frame, c, Mode::Normal, 0, 0, wb, 1);
    for (unsigned i = 0; i < 12; ++i) assert(same(frame[i], {0, 0, 32}));

    c.layout = kTwinRingLayout;
    c.count = 24;
    assert(balanceGroups(c) == 2);
    renderScene(frame, c, Mode::Normal, 0, 0, wb, 0);
    for (unsigned i = 0; i < 12; ++i) assert(same(frame[i], {12, 24, 24}));
    for (unsigned i = 12; i < 24; ++i) assert(same(frame[i], {0, 24, 24}));
    renderScene(frame, c, Mode::Normal, 0, 0, wb, 2);
    for (unsigned i = 0; i < 24; ++i) assert(same(frame[i], i < 12 ? Rgb{0, 0, 0} : Rgb{0, 0, 32}));
}

static void ringBudget() {
    // Varsayılan bütçede 12 LED beyaz kanal başına 85'te kalır. Daha yüksek
    // bütçe daha parlak, ama hiçbir zaman sınırı aşmaz.
    LightConfig c = {{255, 255, 255}, 255, 96, 12, 0, 5, kRingLayout, 0};
    BarBalance wb;
    uint8_t bytes[kFrameSize];
    unsigned previous = 0;
    for (unsigned budget : {kBudget, 6144u, 9216u}) {
        Rgb frame[64];
        renderScene(frame, c, Mode::Normal, 0, 0, wb, 0, budget);
        assert(encode(frame, 12, bytes, budget) > 0);
        unsigned sum = 0;
        for (unsigned i = 0; i < 12; ++i) {
            const uint8_t* p = bytes + kResetBytes + 9*i;
            sum += decode(p) + decode(p+3) + decode(p+6);
        }
        assert(sum <= budget && sum > previous);
        previous = sum;
        if (budget == kBudget) assert(frame[0].r == 85);
    }
    // 9216 bütçe (gb=720) 12 LED tam beyazı sınırlamaz.
    assert(previous == 12u * 765u);
}

int main() {
    balanceFields();
    perBarBalance();
    blueTint();
    pixelBalance();
    stripBytes();
    solidAndLimits();
    orientations();
    perBarDirections();
    animation();
    softLight();
    sceneBrightness();
    ringLayouts();
    ringBalance();
    ringBudget();
    std::puts("LightFrame OK");
}
