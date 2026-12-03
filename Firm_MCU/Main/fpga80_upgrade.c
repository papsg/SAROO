/* Restricted FPGA05/06 -> FPGA80 transition. Never called by the ordinary
 * Saturn command path. The source RBF is staged in AXI SRAM before flash is
 * unlocked, so no SD operation is needed after the first erase. */
#if defined(SAROO_REQUIRED_FPGA_REVISION) || defined(FPGA80_UPGRADE_TEST)
#ifndef FPGA80_UPGRADE_TEST
#include "main.h"
#include "ff.h"
#else
#include <string.h>
#endif
#include "fpga80_upgrade.h"

#if SAROO_REQUIRED_FPGA_REVISION != 128 && !defined(FPGA80_UPGRADE_TEST)
#error FPGA80 transition requires the FPGA80-only MCU profile
#endif

#define UPGRADE_SECTORS 31u
#define FLASH_SECTORS 32u
#define SECTOR_BYTES 4096u
_Static_assert(FPGA80_FLASH_BYTES == UPGRADE_SECTORS*SECTOR_BYTES,
               "Upgrade extent must cover exactly 31 sectors");
_Static_assert(0x24060000u + FPGA80_FLASH_BYTES <= 0x24080000u &&
               0x24050000u + SECTOR_BYTES <= 0x24060000u,
               "Transition buffers must fit disjoint AXI SRAM ranges");

/* These addresses are private to the transition path. No Saturn/CD/GIF
 * workers have started; SD's 4 KiB bounce area remains at 0x24000000. */
#ifdef FPGA80_UPGRADE_TEST
static u8 staged_storage[FPGA80_FLASH_BYTES];
static u8 scratch_storage[SECTOR_BYTES];
static u8 *const staged = staged_storage;
static u8 *const scratch = scratch_storage;
#else
static u8 *const staged = (u8 *)0x24060000u;
static u8 *const scratch = (u8 *)0x24050000u;
#endif
static u8 preimage_hash[FLASH_SECTORS][32];

typedef struct {
    u32 state[8];
    u64 bits;
    u8 block[64];
    u32 used;
} sha256_state;

static const u32 sha256_k[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static u32 rr(u32 x, unsigned n) { return (x >> n) | (x << (32u - n)); }

static void sha_block(sha256_state *s, const u8 *p)
{
    u32 w[16], a=s->state[0], b=s->state[1], c=s->state[2], d=s->state[3];
    u32 e=s->state[4], f=s->state[5], g=s->state[6], h=s->state[7];
    for (unsigned i=0; i<64; ++i) {
        if (i<16) w[i] = (u32)p[4*i]<<24 | (u32)p[4*i+1]<<16 |
                         (u32)p[4*i+2]<<8 | p[4*i+3];
        else {
            u32 x=w[(i-15)&15], y=w[(i-2)&15];
            w[i&15] += (rr(x,7)^rr(x,18)^(x>>3)) + w[(i-7)&15] +
                       (rr(y,17)^rr(y,19)^(y>>10));
        }
        u32 t1=h+(rr(e,6)^rr(e,11)^rr(e,25))+((e&f)^(~e&g))+sha256_k[i]+w[i&15];
        u32 t2=(rr(a,2)^rr(a,13)^rr(a,22))+((a&b)^(a&c)^(b&c));
        h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    s->state[0]+=a; s->state[1]+=b; s->state[2]+=c; s->state[3]+=d;
    s->state[4]+=e; s->state[5]+=f; s->state[6]+=g; s->state[7]+=h;
}

static void sha_init(sha256_state *s)
{
    static const u32 initial[8] = {
        0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
        0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
    };
    memcpy(s->state, initial, sizeof(initial));
    s->bits=0; s->used=0;
}

static void sha_add(sha256_state *s, const u8 *p, u32 n)
{
    s->bits += (u64)n*8u;
    while (n) {
        u32 take = 64u-s->used;
        if (take>n) take=n;
        memcpy(s->block+s->used,p,take);
        s->used+=take; p+=take; n-=take;
        if (s->used==64) { sha_block(s,s->block); s->used=0; }
    }
}

static void sha_end(sha256_state *s, u8 out[32])
{
    u64 bits=s->bits;
    s->block[s->used++]=0x80;
    if (s->used>56) {
        memset(s->block+s->used,0,64-s->used);
        sha_block(s,s->block); s->used=0;
    }
    memset(s->block+s->used,0,56-s->used);
    for (unsigned i=0; i<8; ++i) s->block[56+i]=(u8)(bits>>(56-8*i));
    sha_block(s,s->block);
    for (unsigned i=0; i<8; ++i)
        for (unsigned j=0; j<4; ++j) out[4*i+j]=(u8)(s->state[i]>>(24-8*j));
}

static void sha_digest(const u8 *p, u32 n, u8 out[32])
{
    sha256_state s;
    sha_init(&s); sha_add(&s,p,n); sha_end(&s,out);
}

static int hexval(char c)
{
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    return -1;
}

static int matches_hex(const u8 digest[32], const char *hex)
{
    for (unsigned i=0; i<32; ++i) {
        int hi=hexval(hex[2*i]), lo=hexval(hex[2*i+1]);
        if (hi<0 || lo<0 || digest[i]!=(u8)((hi<<4)|lo)) return 0;
    }
    return hex[64]==0;
}

static u8 reverse_bits(u8 x)
{
    x=(u8)((x>>4)|(x<<4));
    x=(u8)(((x&0xcc)>>2)|((x&0x33)<<2));
    return (u8)(((x&0xaa)>>1)|((x&0x55)<<1));
}

/* Flash operations are separately mocked for failure-injection tests. */
#if defined(FPGA80_UPGRADE_TEST) && !defined(FPGA80_UPGRADE_SPI_TEST)
static int flash_identify(void);
static int flash_status(void);
static int flash_set_status(u8 value);
static int flash_read(u32 address, u8 *dst, u32 count);
static int flash_erase(u32 address);
static int flash_program(u32 address, u8 value);
#else
extern int fspi_init(void);
extern void fspi_setcs(int value);
extern void fspi_delay(void);
extern int fspi_trans(int value);

static int flash_status(void)
{
    int result;
    fspi_setcs(0); fspi_delay();
    fspi_trans(0x05); result=fspi_trans(0);
    fspi_setcs(1); fspi_delay();
    return result;
}

static int flash_wait(u32 seconds)
{
    u32 freq=osKernelGetTickFreq(), start=osKernelGetTickCount();
    if (!freq || freq>1000000u) return -1;
    for (u32 polls=0; polls<3000000u; ++polls) {
        int status=flash_status();
        if (status<0 || status==0xff) return -1;
        if (!(status&1)) return 0;
        if ((u32)(osKernelGetTickCount()-start)>seconds*freq) return -1;
        if ((polls&31u)==31u && osDelay(1)!=osOK) return -1;
    }
    return -1;
}

static int flash_identify(void)
{
    int legacy, jedec;
    fspi_init();
    fspi_setcs(0); fspi_delay();
    fspi_trans(0x90); fspi_trans(0); fspi_trans(0); fspi_trans(0);
    legacy=(fspi_trans(0)<<8)|fspi_trans(0);
    fspi_setcs(1); fspi_delay();
    fspi_setcs(0); fspi_delay();
    fspi_trans(0x9f);
    jedec=(fspi_trans(0)<<16)|(fspi_trans(0)<<8)|fspi_trans(0);
    fspi_setcs(1); fspi_delay();
    return legacy==0xbf8e && jedec==0xbf258e ? 0 : -1;
}

static int flash_set_status(u8 value)
{
    fspi_setcs(0); fspi_delay(); fspi_trans(0x50); fspi_setcs(1); fspi_delay();
    fspi_setcs(0); fspi_delay(); fspi_trans(0x01); fspi_trans(value);
    fspi_setcs(1); fspi_delay();
    return flash_wait(2)==0 && flash_status()==value ? 0 : -1;
}

static int flash_enable(void)
{
    fspi_setcs(0); fspi_delay(); fspi_trans(0x06); fspi_setcs(1); fspi_delay();
    return (flash_status()&0x1e)==0x02 ? 0 : -1;
}

static int flash_read(u32 address, u8 *dst, u32 count)
{
    fspi_setcs(0); fspi_delay();
    fspi_trans(0x0b); fspi_trans(address>>16); fspi_trans(address>>8);
    fspi_trans(address); fspi_trans(0);
    for (u32 i=0; i<count; ++i) dst[i]=(u8)fspi_trans(0);
    fspi_setcs(1); fspi_delay();
    return 0;
}

static int flash_erase(u32 address)
{
    if (flash_enable()) return -1;
    fspi_setcs(0); fspi_delay();
    fspi_trans(0x20); fspi_trans(address>>16); fspi_trans(address>>8);
    fspi_trans(address); fspi_setcs(1); fspi_delay();
    return flash_wait(30)==0 && flash_status()==0 ? 0 : -1;
}

static int flash_program(u32 address, u8 value)
{
    if (flash_enable()) return -1;
    fspi_setcs(0); fspi_delay();
    fspi_trans(0x02); fspi_trans(address>>16); fspi_trans(address>>8);
    fspi_trans(address); fspi_trans(value); fspi_setcs(1); fspi_delay();
    return flash_wait(2)==0 && flash_status()==0 ? 0 : -1;
}
#endif

static int stage_image(void)
{
    FIL file;
    u8 hash[32];
    if (f_open(&file,FPGA80_UPGRADE_FILE,FA_READ)!=FR_OK) return -1;
    if (f_size(&file)!=FPGA80_RBF_BYTES) { f_close(&file); return -1; }
    for (u32 at=0; at<FPGA80_RBF_BYTES; ) {
        UINT got=0, count=FPGA80_RBF_BYTES-at;
        if (count>4096) count=4096;
        if (f_read(&file,staged+at,count,&got)!=FR_OK || got!=count) {
            f_close(&file); return -1;
        }
        at+=count;
    }
    if (f_close(&file)!=FR_OK) return -1;
    sha_digest(staged,FPGA80_RBF_BYTES,hash);
    if (!matches_hex(hash,FPGA80_RBF_SHA256)) return -1;
    for (u32 i=0; i<FPGA80_RBF_BYTES; ++i) staged[i]=reverse_bits(staged[i]);
    memset(staged+FPGA80_RBF_BYTES,0xff,FPGA80_FLASH_BYTES-FPGA80_RBF_BYTES);
    sha_digest(staged,FPGA80_FLASH_BYTES,hash);
    return matches_hex(hash,FPGA80_FLASH_SHA256) ? 0 : -1;
}

static int read_preimage(void)
{
    u8 hash[32];
    for (u32 pass=0; pass<2; ++pass) {
        for (u32 sector=0; sector<FLASH_SECTORS; ++sector) {
            if (flash_read(sector*SECTOR_BYTES,scratch,SECTOR_BYTES)) return -1;
            if (pass==0 && sector==0) {
                u32 non_ff=0;
                for (u32 i=0; i<SECTOR_BYTES; ++i) non_ff |= scratch[i]^0xffu;
                if (!non_ff) return -1; /* A configured older FPGA cannot have an erased header. */
            }
            sha_digest(scratch,SECTOR_BYTES,hash);
            if (pass==0) memcpy(preimage_hash[sector],hash,32);
            else if (memcmp(preimage_hash[sector],hash,32)) return -1;
        }
    }
    return 0;
}

static int mark_attempt(void)
{
    static const char text[]="FPGA80 flash attempt; do not retry after interruption.\n";
    FIL file;
    UINT wrote=0;
    if (f_open(&file,FPGA80_ATTEMPT_FILE,FA_WRITE|FA_CREATE_NEW)!=FR_OK) return -1;
    int ok=f_write(&file,text,sizeof(text)-1,&wrote)==FR_OK && wrote==sizeof(text)-1;
    if (ok) ok=f_sync(&file)==FR_OK;
    if (f_close(&file)!=FR_OK) ok=0;
    if (!ok || f_open(&file,FPGA80_ATTEMPT_FILE,FA_READ)!=FR_OK) return -1;
    char check[sizeof(text)-1];
    UINT got=0;
    ok=f_size(&file)==sizeof(check) &&
       f_read(&file,check,sizeof(check),&got)==FR_OK &&
       got==sizeof(check) && !memcmp(check,text,sizeof(check));
    if (f_close(&file)!=FR_OK) ok=0;
    return ok ? 0 : -1;
}

static int write_image(void)
{
    u8 hash[32];
    if (flash_set_status(0)) {
        flash_set_status(0x1c);
        return -1;
    }
    for (u32 sector=0; sector<UPGRADE_SECTORS; ++sector) {
        u32 address=sector*SECTOR_BYTES;
        if (flash_read(address,scratch,SECTOR_BYTES)) goto fail;
        sha_digest(scratch,SECTOR_BYTES,hash);
        if (memcmp(hash,preimage_hash[sector],32)) goto fail;
        if (!memcmp(scratch,staged+address,SECTOR_BYTES)) continue;
        if (flash_erase(address)) goto fail;
        if (flash_read(address,scratch,SECTOR_BYTES)) goto fail;
        for (u32 i=0; i<SECTOR_BYTES; ++i) if (scratch[i]!=0xff) goto fail;
        for (u32 i=0; i<SECTOR_BYTES; ++i)
            if (staged[address+i]!=0xff && flash_program(address+i,staged[address+i])) goto fail;
        if (flash_read(address,scratch,SECTOR_BYTES) ||
            memcmp(scratch,staged+address,SECTOR_BYTES)) goto fail;
    }
    for (u32 pass=0; pass<2; ++pass) {
        for (u32 sector=0; sector<FLASH_SECTORS; ++sector) {
            u32 address=sector*SECTOR_BYTES;
            if (flash_read(address,scratch,SECTOR_BYTES)) goto fail;
            if (sector<UPGRADE_SECTORS) {
                if (memcmp(scratch,staged+address,SECTOR_BYTES)) goto fail;
            } else {
                sha_digest(scratch,SECTOR_BYTES,hash);
                if (memcmp(hash,preimage_hash[sector],32)) goto fail;
            }
        }
    }
    return flash_set_status(0x1c);
fail:
    /* The marker remains. A failed or ambiguous write is never replayed. */
    flash_set_status(0x1c);
    return -1;
}

static int run_upgrade(void)
{
    FIL marker;
    FRESULT marker_result=f_open(&marker,FPGA80_ATTEMPT_FILE,FA_READ);
    if (marker_result==FR_OK) { f_close(&marker); return -1; }
    if (marker_result!=FR_NO_FILE) return -1;
    if (stage_image()) return -1;
    if (flash_identify() || flash_status()!=0x1c || read_preimage()) return -2;
    if (mark_attempt()) return -1;
    return write_image() ? -2 : 0;
}

int fpga80_upgrade_gate(u16 id, u16 version)
{
    if (id==0x5253 && version==0x1280) return 0;
    if (id!=0x5253 || (version!=0x1205 && version!=0x1206)) {
        printk("FPGA80 required; unsupported %04x/%04x\n",id,version);
        led_event(LEDEV_FPGA_ERROR);
        return 1;
    }
    printk("Restricted FPGA80 upgrade mode from %04x/%04x\n",id,version);
    led_event(LEDEV_BUSY);
    int result=run_upgrade();
    if (result==0) {
        printk("FPGA80 flash verified; disconnect power before normal startup.\n");
        led_event(LEDEV_OK);
    } else {
        printk("FPGA80 upgrade stopped (%d); do not retry an interrupted write.\n",result);
        led_event(result==-1 ? LEDEV_FILE_ERROR : LEDEV_FPGA_ERROR);
    }
    return 1; /* The old runtime can never enter ordinary startup. */
}
#endif
