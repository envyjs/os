#include "synaptics.h"

static uint8_t active, packet[6], packet_used, relative_packet[3], relative_used;
static uint8_t position_valid;
static int32_t last_x, last_y, scroll_remainder;

void synaptics_reset(void) {
    active=packet_used=relative_used=position_valid=0;
    last_x=last_y=scroll_remainder=0;
}

static int sliced(uint8_t value, synaptics_command_fn command) {
    if(!command(0xe6))return 0;
    for(int shift=6;shift>=0;shift-=2)
        if(!command(0xe8)||!command((uint8_t)((value>>shift)&3)))return 0;
    return 1;
}

int synaptics_init(synaptics_command_fn command, synaptics_read_fn read_response) {
    uint8_t info[3];
    synaptics_reset();
    if(!command||!read_response||!command(0xf5))return 0;
    for(uint32_t i=0;i<4;i++)if(!command(0xe8)||!command(0))goto fallback;
    if(!command(0xe9))goto fallback;
    for(uint32_t i=0;i<3;i++)if(!read_response(&info[i]))goto fallback;
    if(info[1]!=0x47)goto fallback;
    /* Enable the Synaptics absolute packet format and resume reporting. */
    if(!sliced(0xc1,command)||!command(0xf3)||!command(0x14)||!command(0xf4))goto fallback;
    active=1;
    return 1;
fallback:
    (void)command(0xf6);
    (void)command(0xf4);
    synaptics_reset();
    return 0;
}

int synaptics_active(void) { return active!=0; }

static void report_relative(const uint8_t *p, synaptics_pointer_fn report) {
    int32_t dx=(int32_t)p[1]-((p[0]&16u)?256:0);
    int32_t dy=(int32_t)p[2]-((p[0]&32u)?256:0);
    if(p[0]&0xc0u)dx=dy=0;
    uint8_t buttons=p[0]&7u;
    if(buttons&4u) {
        scroll_remainder-=dy;
        int32_t wheel=scroll_remainder/8;
        scroll_remainder-=wheel*8;
        report(0,0,buttons,wheel);
    } else {
        scroll_remainder=0;
        report(dx,-dy,buttons,0);
    }
}

static void report_absolute(const uint8_t *p, int32_t max_x, int32_t max_y,
                            synaptics_pointer_fn report) {
    /* Synaptics pass-through packets carry a three-byte TrackPoint packet. */
    if((p[0]&0xfcu)==0x84u&&(p[3]&0xccu)==0xc4u) {
        uint8_t point[3]={p[1],p[4],p[5]};
        report_relative(point,report);
        return;
    }
    uint8_t w=(uint8_t)(((p[0]&0x30u)>>2)|((p[0]&0x04u)>>1)|((p[3]&0x04u)>>2));
    uint16_t x=(uint16_t)(((p[3]&0x10u)<<8)|((p[1]&0x0fu)<<8)|p[4]);
    uint16_t y=(uint16_t)(((p[3]&0x20u)<<7)|((p[1]&0xf0u)<<4)|p[5]);
    if(!p[2]||w==2){position_valid=0;return;}
    int32_t px=((int32_t)x-1472)*max_x/4000;
    int32_t py=(4448-(int32_t)y)*max_y/3040;
    if(px<0)px=0;if(px>max_x)px=max_x;
    if(py<0)py=0;if(py>max_y)py=max_y;
    int32_t dx=position_valid?px-last_x:0;
    int32_t dy=position_valid?py-last_y:0;
    last_x=px;last_y=py;position_valid=1;
    report(dx,dy,p[0]&3u,0);
}

int synaptics_feed(uint8_t byte, int32_t max_x, int32_t max_y, synaptics_pointer_fn report) {
    if(!active||!report)return 0;
    if(relative_used) {
        relative_packet[relative_used++]=byte;
        if(relative_used==3){relative_used=0;report_relative(relative_packet,report);}
        return 1;
    }
    if(!packet_used) {
        if((byte&0xc0u)!=0x80u) {
            /* Accept relative-mode reports from firmware that ignores mode set. */
            if((byte&0xc8u)!=0x08u||byte==0xfa||byte==0xfe)return 1;
            relative_packet[0]=byte;relative_used=1;return 1;
        }
        packet[packet_used++]=byte;
        return 1;
    }
    packet[packet_used++]=byte;
    if(packet_used==4&&(packet[3]&0xc0u)!=0xc0u) {
        packet_used=0;
        for(uint32_t i=1;i<4;i++)if((packet[i]&0xc0u)==0x80u) {
            uint32_t remaining=4-i;
            for(uint32_t j=0;j<remaining;j++)packet[j]=packet[i+j];
            packet_used=(uint8_t)remaining;break;
        }
        return 1;
    }
    if(packet_used<6)return 1;
    packet_used=0;
    if((packet[0]&0xc0u)!=0x80u||(packet[3]&0xc0u)!=0xc0u) {
        for(uint32_t i=1;i<6;i++)if((packet[i]&0xc0u)==0x80u) {
            uint32_t remaining=6-i;
            for(uint32_t j=0;j<remaining;j++)packet[j]=packet[i+j];
            packet_used=(uint8_t)remaining;break;
        }
        return 1;
    }
    report_absolute(packet,max_x,max_y,report);
    return 1;
}
