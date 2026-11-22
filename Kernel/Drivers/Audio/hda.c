#include "hda.h"
#include "../../Arch/x86/io.h"

#define PCI_ADDRESS 0xcf8
#define PCI_DATA 0xcfc
#define HDA_CLASS 0x040300u
#define HDA_GCAP 0x00
#define HDA_GCTL 0x08
#define HDA_STATESTS 0x0e
#define HDA_ICOI 0x60
#define HDA_ICII 0x64
#define HDA_ICIS 0x68
#define HDA_ICIS_BUSY 1u
#define HDA_ICIS_RESPONSE 2u
#define HDA_CODEC_GET_PARAMETER 0xf00u
#define HDA_PARAMETER_VENDOR_ID 0x00u

static volatile uint8_t *registers;
static uint16_t codecs;
static uint32_t codec_ids[15];
static uint32_t probe_status=HDA_STATUS_NOT_FOUND;

static uint32_t pci_read(uint32_t address,uint8_t offset){
    out32(PCI_ADDRESS,address|(offset&0xfcu));return in32(PCI_DATA);
}
static void pci_write(uint32_t address,uint8_t offset,uint32_t value){
    out32(PCI_ADDRESS,address|(offset&0xfcu));out32(PCI_DATA,value);
}
static uint32_t mmio_read(uint32_t offset){return *(volatile uint32_t *)(registers+offset);}
static void mmio_write(uint32_t offset,uint32_t value){*(volatile uint32_t *)(registers+offset)=value;}
static uint16_t mmio_read16(uint32_t offset){return *(volatile uint16_t *)(registers+offset);}
static void mmio_write16(uint32_t offset,uint16_t value){*(volatile uint16_t *)(registers+offset)=value;}

static int immediate_verb(uint8_t codec,uint8_t node,uint16_t verb,uint8_t payload,uint32_t *response){
    uint32_t command=(uint32_t)codec<<28|(uint32_t)node<<20|(uint32_t)verb<<8|payload;
    for(uint32_t n=0;n<1000000;n++)if(!(mmio_read16(HDA_ICIS)&HDA_ICIS_BUSY))break;
    if(mmio_read16(HDA_ICIS)&HDA_ICIS_BUSY)return 0;
    mmio_write(HDA_ICOI,command);
    mmio_write16(HDA_ICIS,HDA_ICIS_BUSY);
    for(uint32_t n=0;n<1000000;n++)if(!(mmio_read16(HDA_ICIS)&HDA_ICIS_BUSY))break;
    uint16_t status=mmio_read16(HDA_ICIS);
    if(status&HDA_ICIS_RESPONSE){if(response)*response=mmio_read(HDA_ICII);mmio_write16(HDA_ICIS,HDA_ICIS_RESPONSE);return 1;}
    return 0;
}

int hda_init(void){
    registers=0;codecs=0;for(uint32_t i=0;i<15;i++)codec_ids[i]=0;
    probe_status=HDA_STATUS_NOT_FOUND;
    for(uint32_t bus=0;bus<256;bus++)for(uint32_t device=0;device<32;device++){
        uint32_t address=0x80000000u|(bus<<16)|(device<<11),first=pci_read(address,0);
        if((first&0xffffu)==0xffffu)continue;
        uint32_t functions=(pci_read(address,0x0c)&0x00800000u)?8u:1u;
        for(uint32_t function=0;function<functions;function++){
            uint32_t fn=address|(function<<8),identity=pci_read(fn,0);
            if((identity&0xffffu)==0xffffu||((pci_read(fn,8)>>8)&0xffff00u)!=HDA_CLASS)continue;
            probe_status=HDA_STATUS_BAD_BAR;
            uint32_t bar=pci_read(fn,0x10),type=(bar>>1)&3u;
            if((bar&1u)||type==3u||(type==2u&&pci_read(fn,0x14)))continue;
            /* HDA MMIO is commonly assigned near the top of the 32-bit range. */
            uint32_t base=bar&~15u;if(base<0x10000000u||base>0xffffff80u)continue;
            uint32_t command=pci_read(fn,4);pci_write(fn,4,command|2u|4u);
            registers=(volatile uint8_t *)(uintptr_t)base;
            probe_status=HDA_STATUS_MMIO_INVALID;
            if(!mmio_read(HDA_GCAP)||mmio_read(HDA_GCAP)==0xffffffffu){registers=0;continue;}
            probe_status=HDA_STATUS_RESET_FAILED;
            goto found_controller;
        }
    }
    return 0;

found_controller:
    ;
    /* Reset the HDA link using the controller's documented global reset bit. */
    uint32_t control=mmio_read(HDA_GCTL);mmio_write(HDA_GCTL,control&~1u);
    uint32_t n;for(n=0;n<1000000;n++)if(!(mmio_read(HDA_GCTL)&1u))break;
    if(n==1000000)return 0;
    for(volatile uint32_t delay=0;delay<10000;delay++)__asm__ volatile("pause");
    mmio_write(HDA_GCTL,mmio_read(HDA_GCTL)|1u);
    for(n=0;n<1000000;n++)if(mmio_read(HDA_GCTL)&1u)break;
    if(n==1000000)return 0;
    for(volatile uint32_t delay=0;delay<10000;delay++)__asm__ volatile("pause");

    uint16_t state=mmio_read16(HDA_STATESTS);codecs=state&0x7fffu;
    for(uint8_t address=0;address<15;address++)if(codecs&(1u<<address)){
        uint32_t id=0;
        if(immediate_verb(address,0,HDA_CODEC_GET_PARAMETER,HDA_PARAMETER_VENDOR_ID,&id))codec_ids[address]=id;
        else codecs&=(uint16_t)~(1u<<address);
    }
    probe_status=HDA_STATUS_READY;
    return 1;
}
uint16_t hda_codec_mask(void){return codecs;}
uint32_t hda_codec_id(uint8_t address){return address<15?codec_ids[address]:0;}
uint32_t hda_probe_status(void){return probe_status;}
