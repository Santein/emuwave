/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NIGHT_DRIVE_ROAD_H
#define NIGHT_DRIVE_ROAD_H

#include "road-art.h"
#include "world.h"
#define VIEW_W 120
#define VIEW_H ART_H
#define VIEW_Y 18
#define LCD_W 240
#define INK HB_RGB(10,9,21)
#define LIGHT HB_RGB(252,231,236)

static uint16_t image[VIEW_H][VIEW_W], lcd[LCD_W*8];
static uint32_t last_draw;
static const char *const scene_titles[] = {"CITY", "COAST", "TUNNEL"};

typedef struct { int x,y; } Point;
typedef struct { int x,y,half,scale; } Projection;
typedef struct { const uint8_t *indices; const uint16_t *palette; } Texture;
static const Texture front = {facade_pixels,facade_palette};
static const Texture sidewall = {glass_pixels,glass_palette};

static int limit(int n,int lo,int hi) { return n < lo ? lo : n > hi ? hi : n; }

static uint16_t blend_color(uint16_t base,uint16_t light,unsigned amount)
{
    unsigned inverse = 16u-amount;
    uint32_t rb = (base & 0xf81fu)*inverse + (light & 0xf81fu)*amount;
    uint32_t g = (base & 0x07e0u)*inverse + (light & 0x07e0u)*amount;
    return (uint16_t)(((rb >> 4) & 0xf81fu) | ((g >> 4) & 0x07e0u));
}

static void point(int x,int y,uint16_t color)
{
    if ((unsigned)x < VIEW_W && (unsigned)y < VIEW_H) image[y][x] = color;
}

static void span(int x0,int x1,int y,uint16_t color)
{
    if ((unsigned)y >= VIEW_H) return;
    if (x0 < 0) x0 = 0;
    if (x1 > VIEW_W) x1 = VIEW_W;
    for (int x = x0; x < x1; ++x) image[y][x] = color;
}

static void line(Point a,Point b,uint16_t color)
{
    int dx = b.x-a.x, dy = b.y-a.y;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    dx *= sx;
    dy *= sy;
    int err = dx-dy;
    for (;;) {
        point(a.x,a.y,color);
        if (a.x == b.x && a.y == b.y) break;
        int e = 2*err;
        if (e > -dy) { err -= dy; a.x += sx; }
        if (e < dx) { err += dx; a.y += sy; }
    }
}

static void panel(Point a,Point b,Point c,Point d,uint16_t color)
{
    const Point vertices[] = {a,b,c,d};
    int top = VIEW_H, bottom = 0;
    for (unsigned i = 0; i < 4; ++i) {
        if (vertices[i].y < top) top = vertices[i].y;
        if (vertices[i].y > bottom) bottom = vertices[i].y;
    }
    for (int y = limit(top,0,VIEW_H); y < limit(bottom,0,VIEW_H); ++y) {
        int left = VIEW_W, right = -1;
        for (unsigned i = 0; i < 4; ++i) {
            Point u = vertices[i], v = vertices[(i+1u)&3u];
            if (u.y > v.y) { Point swap = u; u = v; v = swap; }
            if (y < u.y || y >= v.y) continue;
            int x = u.x+(v.x-u.x)*(y-u.y)/(v.y-u.y);
            if (x < left) left = x;
            if (x > right) right = x;
        }
        span(left,right+1,y,color);
    }
}

static void textured_wall(const Texture *tex,int x0,int x1,int top,int bottom)
{
    int width = x1-x0, high = bottom-top;
    if (width <= 0 || high <= 0) return;
    int first = limit(x0,0,VIEW_W), last = limit(x1,0,VIEW_W);
    for (int y = limit(top,0,VIEW_H); y < limit(bottom,0,VIEW_H); ++y) {
        int source_y = (y-top)*TEX/high;
        const uint8_t *slice = tex->indices+source_y*TEX;
        for (int x = first; x < last; ++x)
            image[y][x] = tex->palette[slice[(x-x0)*TEX/width]];
    }
}

static int bend_at(uint32_t distance)
{
    static const int8_t wheel[] = {
        0,12,24,36,47,58,68,76,84,91,96,98,100,98,96,91,
        84,76,68,58,47,36,24,12,0,-12,-24,-36,-47,-58,-68,-76,
        -84,-91,-96,-98,-100,-98,-96,-91,-84,-76,-68,-58,-47,-36,-24,-12,
    };
    unsigned step = (distance/2800u)%48u;
    int from = wheel[step], to = wheel[(step+1u)%48u];
    return from + (to-from)*(int)(distance%2800u)/2800;
}

static int center_of(int scale,int curve)
{
    int far = 256-scale;
    return VIEW_W/2+curve*((far*far)>>8)/256;
}

static int road_half(int scale) { return 3+scale*52/256; }

static Projection project(int z,int curve)
{
    int scale = (8*65536)/(z+8*256);
    int floor = HORIZON+scale*(VIEW_H-HORIZON)/256;
    // Clip the silhouette at the distant end of the road before it enters view.
    int size = scale > 22 ? (scale-22)*256/(256-22) : 0;
    return (Projection){center_of(scale,curve),floor,road_half(scale),size};
}

static uint32_t noise_key(uint32_t key)
{
    key ^= key >> 16;
    key *= 0x7feb352du;
    key ^= key >> 15;
    return key;
}

static void ground(int curve)
{
    const uint8_t *strip = sky_pixels + (SKY_W-VIEW_W)/2-curve/2;
    for (int y = 0; y < HORIZON; ++y) {
        for (int x = 0; x < VIEW_W; ++x) image[y][x] = sky_palette[strip[x]];
        strip += SKY_W;
    }
    for (int y = HORIZON; y < VIEW_H; ++y) {
        int scale = (y-HORIZON)*256/(VIEW_H-HORIZON);
        int x0 = center_of(scale,curve), half = road_half(scale);
        unsigned z = (unsigned)limit((8*65536)/(scale+6)-8*256,0,(CELLS-2u)*CELL);
        uint32_t at = traveled%CELL+z;
        unsigned cell = at/CELL;
        const Section *near = ahead(cell), *far = ahead(cell+1u);
        int shore = near->shore+((int)far->shore-near->shore)*(int)(at%CELL)/(int)CELL;
        int bank = (255-shore)*scale/1900;
        int left = x0-half, right = x0+half;
        unsigned texture_y = ((traveled+z)>>8)%TEX;
        const uint8_t *wet = asphalt_pixels+texture_y*TEX;
        const uint8_t *ocean = water_pixels+texture_y*TEX;
        for (int x = 0; x < VIEW_W; ++x) {
            int side = x < x0 ? left-x : x-right;
            int tx = (x*TEX)/VIEW_W;
            uint16_t color;
            if (side > bank+3 && shore > 14) {
                unsigned u = (unsigned)(tx+(y/9))%TEX;
                color = water_palette[ocean[u]];
            } else {
                color = asphalt_palette[wet[tx]];
                if (side <= 0) {
                    unsigned sheen = ((traveled+z) & 4095u) < 1120u ? 5 : 3;
                    color = blend_color(HB_RGB(25,20,43),color,sheen);
                }
            }
            image[y][x] = color;
        }
        uint16_t edge = HB_RGB(224,124,161);
        point(left,y,edge);
        point(right,y,edge);
        if ((traveled+z)%4224u < 1290u) {
            uint16_t paint = HB_RGB(181,156,181);
            point(x0-half/3,y,paint);
            point(x0+half/3,y,paint);
        }
        int rail = scale/70;
        if (rail && shore > 40) {
            point(left-rail-1,y-rail,HB_RGB(117,111,131));
            point(right+rail+1,y-rail,HB_RGB(146,123,136));
        }
    }
}

static void tower(Projection p,int sign,uint8_t level,uint32_t key)
{
    int width = 2+(13+(int)(key%20u))*p.scale/200;
    int high = 2+(60+(int)(key%54u)+level/2)*p.scale/195;
    int inward = p.x+sign*(p.half+2+(11+(int)(key%13u))*p.scale/200);
    int outward = inward+sign*width;
    int top = p.y-high, cap = p.scale/32;
    int left = sign < 0 ? outward : inward, right = sign < 0 ? inward : outward;
    if (right <= 0 || left >= VIEW_W) return;

    int shoulder = inward-sign*(1+p.scale/32);
    panel((Point){inward,p.y},(Point){shoulder,p.y-2},
          (Point){shoulder,top+cap},(Point){inward,top},HB_RGB(36,26,56));
    textured_wall((key & 16u) ? &front : &sidewall,left,right,top,p.y);
    line((Point){left,top},(Point){right-1,top},HB_RGB(119,54,104));
    uint16_t trim = key & 4u ? HB_RGB(247,53,132) : HB_RGB(74,204,217);
    line((Point){inward,top},(Point){inward,p.y-1},trim);
    if (p.scale >= 25) {
        int height = 1+p.scale/72;
        span(left+1,right-1,top+height,HB_RGB(193,76,143));
        if (key & 1u) line((Point){(left+right)/2,top},(Point){(left+right)/2,top-1-cap},trim);
    }
}

static void palm(Projection p,int sign,uint32_t key)
{
    int h = 2+(51+(int)(key%22u))*p.scale/160;
    int base = p.x+sign*(p.half+3+26*p.scale*p.scale/(256*256));
    int top = p.y-h;
    int lean = base+sign*h/7;
    line((Point){base,p.y},(Point){lean,top},HB_RGB(32,16,36));
    if (h >= 9) line((Point){base+sign,p.y},(Point){lean,top},HB_RGB(65,35,55));
    for (int branch = -2; branch <= 2; ++branch) {
        int x = lean+branch*h/5;
        int y = top-h/5+(branch*branch)*h/20;
        line((Point){lean,top},(Point){x,y},INK);
        line((Point){x,y},(Point){x+branch*h/11,y+2+h/8},INK);
    }
    point(lean,top,HB_RGB(177,77,104));
}

static uint16_t concrete_at(unsigned key,int part)
{
    unsigned index = (unsigned)((part+1)*9)*TEX + (key%TEX);
    uint16_t tint = concrete_palette[concrete_pixels[index]];
    return blend_color(HB_RGB(19,31,43),tint,part == 2 ? 3u : 7u);
}

typedef struct { Point rim[6]; } Portal;

static Portal portal(Projection p,uint8_t canopy)
{
    int height = 2+(87+canopy/5)*p.scale/256;
    int outer = p.half+1+p.scale/8;
    int inner = p.half*3/4+1;
    int top = p.y-height;
    return (Portal){{{p.x-outer,p.y},{p.x-outer,top+height/3},{p.x-inner,top},
                     {p.x+inner,top},{p.x+outer,top+height/3},{p.x+outer,p.y}}};
}

static void lining(Portal near,Portal far,uint32_t key,uint8_t seaside)
{
    for (int i = 0; i < 5; ++i) {
        if (seaside && i == 4) continue;
        uint16_t material = concrete_at((unsigned)key,i < 3 ? i : 4-i);
        panel(near.rim[i],near.rim[i+1],far.rim[i+1],far.rim[i],material);
    }
}

static void portal_frame(Portal opening,int scale)
{
    uint16_t trim = HB_RGB(66,124,139), inset = HB_RGB(29,63,76);
    for (int i = 0; i < 5; ++i) {
        Point a = opening.rim[i], b = opening.rim[i+1];
        line(a,b,trim);
        if (scale > 34) line((Point){a.x,a.y+1},(Point){b.x,b.y+1},inset);
    }
    int w = 1+scale/55;
    int left = opening.rim[2].x, right = opening.rim[3].x, y = opening.rim[2].y;
    span(left,left+w,y+1,HB_RGB(130,234,216));
    span(right-w,right,y+1,HB_RGB(130,234,216));
}

static void crossbeam(Portal opening,int scale,uint8_t intensity)
{
    int lo = opening.rim[2].x, hi = opening.rim[3].x;
    int y = opening.rim[2].y, depth = 1+scale*(68+intensity/5)/4096;
    for (int j = 0; j < depth; ++j)
        span(lo,hi+1,y+j,j == depth-1 ? HB_RGB(165,137,111) : HB_RGB(76,73,91));
}

static void gantry(Projection p,uint8_t intensity)
{
    int width = p.half+2+p.scale/12;
    int top = p.y-(101+intensity/13)*p.scale/256-2;
    uint16_t steel = HB_RGB(75,77,106), light = HB_RGB(253,177,106);
    line((Point){p.x-width,p.y},(Point){p.x-width,top},steel);
    line((Point){p.x+width,p.y},(Point){p.x+width,top},steel);
    span(p.x-width,p.x+width+1,top,steel);
    if (p.scale >= 17) {
        span(p.x-width/2,p.x+width/2+1,top+1,HB_RGB(41,32,55));
        point(p.x-width/2,top+2,light);
        point(p.x+width/2,top+2,light);
    }
}

static void lamppost(Projection p,int side,uint32_t key)
{
    int x = p.x+side*(p.half+1+p.scale/18);
    int up = p.y-1-(51*p.scale/256);
    int end = x-side*(p.scale/36);
    line((Point){x,p.y},(Point){x,up},HB_RGB(61,56,89));
    span(end-p.scale/95,end+p.scale/95+1,up,key & 1u ? HB_RGB(117,225,230) : HB_RGB(243,87,152));
}

static void scenery(int curve)
{
    int position = (int)(traveled%CELL);
    for (int n = (int)CELLS-1; n >= 0; --n) {
        int z = n*(int)CELL-position;
        const Section *section = ahead((unsigned)n);
        const Section *far = ahead((unsigned)n+1u);
        uint32_t key = noise_key(course_cell+(unsigned)n);
        if (n != 0 && z > 0) {
            Projection p = project(z,curve);
            for (int side = -1; p.scale > 0 && side <= 1; side += 2) {
                unsigned pattern = key >> (side < 0 ? 2 : 10);
                unsigned density = section->towers+56u;
                unsigned open = side < 0 ? section->shore/2u : section->shore;
                if (section->canopy < 85u && pattern%200u+open < density)
                    tower(p,side,section->towers,pattern);
                else if (section->shore >= 42u && section->canopy < 73u)
                    palm(p,side,pattern);
                if (section->canopy < 65u && ((unsigned)n+course_cell)%3u == 0) lamppost(p,side,key);
            }
            if (p.scale > 0 && section->gantry >= 43u && section->canopy < 62u) gantry(p,section->gantry);
        }
        if (section->canopy >= 62u) {
            Projection p = project(z < 0 ? 0 : z,curve);
            Portal opening = portal(p,section->canopy);
            uint8_t seaside = section->shore >= 72u || far->shore >= 72u;
            if (n < (int)CELLS-1 && far->canopy >= 62u)
                lining(opening,portal(project(z+(int)CELL,curve),far->canopy),key,seaside);
            if (n > 0 && p.scale > 0) {
                portal_frame(opening,p.scale);
                if (section->gantry >= 43u) crossbeam(opening,p.scale,section->gantry);
            }
        }
    }
}

static void drizzle(uint32_t distance)
{
    for (unsigned i = 0; i < 16u; ++i) {
        int x = (int)((i*59u+i*i*11u+(distance>>9))%120u);
        int y = (int)((i*31u+(distance>>5)*(1u+i%3u))%109u);
        if (y >= VIEW_H) continue;
        point(x,y,blend_color(image[y][x],HB_RGB(147,154,185),3));
    }
}

static void tail_reflection(int x,int y)
{
    uint16_t red = HB_RGB(168,42,79);
    for (int j = 0; j < 11 && y+j < VIEW_H; ++j) {
        for (int side = -1; side <= 1; side += 2) {
            int middle = x+side*12;
            int wide = 2+j/3;
            for (int i = -wide; i <= wide; ++i) {
                int pos = middle+i;
                int edge = i < 0 ? -i : i;
                unsigned weight = (unsigned)((11-j)*(wide+1-edge)/10);
                if ((unsigned)pos < VIEW_W)
                    image[y+j][pos] = blend_color(image[y+j][pos],red,weight);
            }
        }
    }
}
typedef struct { int x,y; } Plate;

static Plate car(uint32_t distance)
{
    int center = center_of((82-HORIZON)*256/(VIEW_H-HORIZON),bend_at(distance)*17/100) + bend_at(distance+24000u)/36;
    int top = 61 + (int)((distance >> 9) & 1u);
    int left = center-CAR_W/2;
    tail_reflection(center,top+CAR_H-2);
    for (int y = 0; y < CAR_H; ++y) {
        for (int x = 0; x < CAR_W; ++x) {
            uint8_t pixel = auto_pixels[y*CAR_W+x];
            if (!pixel) continue;
            point(left+x,top+y,auto_palette[pixel]);
        }
    }
    return (Plate){center*2,(top+20)*2};
}

static void plate_row(uint16_t *row,int center,int y)
{
    // Draw the plate after scaling the scenery so its lettering stays at native LCD size.
    static const uint8_t letters[4][5] = {{9,13,11,9,9},{7,4,4,4,7},{7,5,7,5,7},{7,4,7,5,7}};
    static const int lefts[] = {-9,-4,1,5};
    uint16_t border = __builtin_bswap16(HB_RGB(110,107,128));
    uint16_t white = __builtin_bswap16(HB_RGB(210,205,192));
    for (int i = -10; i < 10; ++i) row[center+i] = y == 0 || y == 6 ? border : white;
    if (y == 0 || y == 6) return;
    for (int i = 0; i < 4; ++i) {
        int width = i == 0 ? 4 : 3;
        for (int x = 0; x < width; ++x)
            if (letters[i][y-1] & (1u << (width-1-x)))
                row[center+lefts[i]+x] = __builtin_bswap16(INK);
    }
}

static void present(Plate plate)
{
    for (int top = 0; top < VIEW_H; top += 4) {
        int rows = VIEW_H-top < 4 ? VIEW_H-top : 4;
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < VIEW_W; ++x) {
                uint16_t color = __builtin_bswap16(image[top+y][x]);
                lcd[2*y*LCD_W+2*x] = lcd[2*y*LCD_W+2*x+1] = color;
                lcd[(2*y+1)*LCD_W+2*x] = lcd[(2*y+1)*LCD_W+2*x+1] = color;
            }
        }
        for (int y = 0; y < rows*2; ++y) {
            int line = (top*2+y)-plate.y;
            if ((unsigned)line < 7u) plate_row(lcd+y*LCD_W,plate.x,line);
        }
        host->blit(0,VIEW_Y+top*2,LCD_W,rows*2,lcd);
    }
}

static void hud(uint8_t full,uint8_t scene,uint32_t step,uint8_t play,uint8_t energy)
{
    static uint8_t last_scene = NO_NOTE, last_sound = NO_NOTE, last_tempo;
    if (full || last_sound != settings.selection) {
        host->fill(0,0,LCD_W,VIEW_Y,INK);
        host->text(6,0,100,0,"NIGHT DRIVE",LIGHT,0);
        host->text(106,0,126,0,selections[settings.selection],HB_RGB(241,134,173),2);
        last_sound = settings.selection;
    }
    if (full || scene != last_scene || last_tempo != settings.patch.bpm) {
        char tempo_text[12];
        format_number(tempo_text,settings.patch.bpm," BPM");
        host->fill(0,220,LCD_W,20,INK);
        host->text(6,222,104,0,scene_titles[scene],LIGHT,0);
        host->text(168,222,65,0,tempo_text,LIGHT,2);
        last_tempo = settings.patch.bpm;
        last_scene = scene;
    }
    for (uint8_t i = 0; i < 4; ++i) {
        uint16_t color = play && ((step>>2)&3u) == i ? HB_RGB(172,223,227) :
                         energy > 43u*i + 30u ? HB_RGB(230,99,150) : HB_RGB(53,45,75);
        host->fill(108+11*i,228,7,3,color);
    }
    host->fill(154,228,4,3,clip.count ? HB_RGB(170,231,186) : HB_RGB(53,45,75));
}

static void control_value(int x,int y,const char *label,int value)
{
    char text[8];
    format_number(text,value,"");
    host->text(x,y,68,0,label,LIGHT,0);
    host->text(x+68,y,38,0,text,HB_RGB(247,153,187),2);
}

static void control_panel(uint32_t now)
{
    if (edit_open) {
        host->fill(7,25,226,57,INK);
        host->fill(7,25,226,1,HB_RGB(230,99,150));
        host->text(14,29,116,0,presets[settings.preset].name,HB_RGB(247,153,187),0);
        host->text(122,29,102,0,algorithm_name(),HB_RGB(171,225,230),2);
        control_value(14,46,"TONE",settings.patch.tone);
        control_value(120,46,"DELAY",settings.patch.delay);
        control_value(14,63,"TEMPO",settings.patch.bpm);
        control_value(120,63,"DRUMS",settings.patch.drums);
    }

    static uint8_t last_revision;
    if (clip_revision != last_revision) {
        last_revision = clip_revision;
        notice("LOOP","2 BARS");
    }
    const char *label = 0, *value = 0;
    if (notice_label && (int32_t)(notice_until-now) > 0) {
        label = notice_label;
        value = notice_value;
    } else if (rec_state != REC_IDLE) {
        label = "REC";
        value = rec_state == REC_ARMED ? "ARMED" : rec_state == REC_FULL ? "TAKE FULL" :
                rec_bar ? "BAR 2 / 2" : "BAR 1 / 2";
    }
    if (label) {
        host->fill(0,199,LCD_W,21,INK);
        host->fill(0,199,LCD_W,1,HB_RGB(125,52,96));
        host->text(8,201,109,0,label,LIGHT,0);
        host->text(108,201,124,0,value,HB_RGB(247,153,187),2);
    }
}

static void draw(uint32_t full)
{
    if (save_ready) {
        __asm__ volatile("" ::: "memory");
        int result = HB_HOST_HAS(host,bank_save) ? host->bank_save(&flash_copy,sizeof flash_copy) : -1;
        save_ready = 0;
        notice("PROJECT",result == 0 ? "SAVED" : "SAVE ERROR");
    }
    uint32_t now = host->ms();
    uint32_t dt = last_draw ? now-last_draw : 35u;
    if (!full && dt < 35u) return;
    last_draw = now;
    if (dt > 90u) dt = 90u;
    uint32_t levels = stem_levels, step = clock_steps;
    uint8_t play = running;
    advance_course(dt,levels,play,step);
    uint8_t scene = district(ahead(1));
    if (HB_HOST_HAS(host,blit)) {
        int curve = bend_at(traveled)*17/100;
        ground(curve);
        drizzle(traveled);
        scenery(curve);
        present(car(traveled));
    }
    unsigned meter = 0;
    for (unsigned i = 0; i < SOUNDS; ++i) meter += (uint8_t)(levels >> (8u*i));
    hud(full,scene,step,play,cap_byte(meter));
    control_panel(now);
    host->led(HB_BTN_GLO,handled_scene != next_scene ? 1u : 2u);
    host->led(HB_BTN_PLAY,play ? 1u : 2u);
    host->led(HB_BTN_SEL,settings.patch.scale ? 1u : 2u);
    host->led(HB_BTN_SAVE,2u);
    host->led(HB_BTN_FX,settings.patch.fx ? 1u : 2u);
    host->led(HB_BTN_LFO,settings.patch.lfo ? 1u : 2u);
    host->led(HB_BTN_ENV,settings.patch.envelope != CLASSIC ? 1u : 2u);
    host->led(HB_BTN_ARP,settings.patch.arp ? 1u : 2u);
    host->led(HB_BTN_SEQ,settings.patch.groove != CRUISE ? 1u : 2u);
    host->led(HB_BTN_REC,rec_state != REC_IDLE ? 1u : 2u);
    host->led(HB_BTN_EDIT,edit_open ? 1u : 2u);
    host->led(HB_BTN_HOME,2u);
    host->led(HB_BTN_OCT_DOWN,settings.octave ? 2u : 0u);
    host->led(HB_BTN_OCT_UP,settings.octave < 4u ? 2u : 0u);
    for (uint8_t i = 0; i < 27; ++i) host->led(HB_LED_KEY(i),keys[i] != NO_NOTE ? 2 : 0);
    hb_key0(host,29+12*settings.octave);
    if (sound_dirty) {
        if (HB_HOST_HAS(host,sound_name)) host->sound_name(selections[settings.selection]);
        sound_dirty = 0;
    }
}
#endif
