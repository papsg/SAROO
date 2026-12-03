
#include "main.h"

/******************************************************************************/

#define REG8(x)  ( *(volatile unsigned char*) (x) )
#define REG16(x) ( *(volatile unsigned short*)(x) )
#define REG(x)   ( *(volatile unsigned int*)  (x) )

#define FPGA_BASE 0x60000000

#define FIRM_ADDR 0x61000000
#define IMGINFO_ADDR 0x61080000
#define SYSINFO_ADDR 0x610a3000
#define SAVINFO_ADDR 0x610a4000
#define TMPBUFF_ADDR 0x610c7000


/* Offsets in the shared graphics SDRAM window at 0x61400000. */
#define COVER_INDEX_OFFSET 0x60000u
#define COVER_CACHE_OFFSET 0xe0000u

#define STIRQ_CDC  0x0001
#define STIRQ_CMD  0x0002
#define STIRQ_DAT  0x0004

#define ST_CTRL   REG16(FPGA_BASE+0x04)
#define ST_STAT   REG16(FPGA_BASE+0x06)
#define FIFO_DATA REG16(FPGA_BASE+0x08)
#define FIFO_STAT REG16(FPGA_BASE+0x0c)
#define FIFO_RCNT REG16(FPGA_BASE+0x0e)
#define SS_CMD    REG16(FPGA_BASE+0x10)
#define SS_ARG    REG16(FPGA_BASE+0x12)
#define SS_CTRL   REG16(FPGA_BASE+0x14)

#define RESP1     REG16(FPGA_BASE+0x18)
#define RESP2     REG16(FPGA_BASE+0x1a)
#define RESP3     REG16(FPGA_BASE+0x1c)
#define RESP4     REG16(FPGA_BASE+0x1e)
#define SSCR1     REG16(FPGA_BASE+0x20)
#define SSCR2     REG16(FPGA_BASE+0x22)
#define SSCR3     REG16(FPGA_BASE+0x24)
#define SSCR4     REG16(FPGA_BASE+0x26)
#define HIRQ      REG16(FPGA_BASE+0x28)
#define HMSK      REG16(FPGA_BASE+0x2a)
#define HIRQ_CLR  REG16(FPGA_BASE+0x2c)
#define SS_MRGB   REG16(FPGA_BASE+0x2e)



#define HIRQ_CMOK      0x0001
#define HIRQ_DRDY      0x0002
#define HIRQ_CSCT      0x0004
#define HIRQ_BFUL      0x0008
#define HIRQ_PEND      0x0010
#define HIRQ_DCHG      0x0020
#define HIRQ_ESEL      0x0040
#define HIRQ_EHST      0x0080
#define HIRQ_ECPY      0x0100
#define HIRQ_EFLS      0x0200
#define HIRQ_SCDQ      0x0400
#define HIRQ_MPED      0x0800
#define HIRQ_MPCM      0x1000
#define HIRQ_MPST      0x2000

#define STAT_BUSY      0x00
#define STAT_PAUSE     0x01
#define STAT_STANDBY   0x02
#define STAT_PLAY      0x03
#define STAT_SEEK      0x04
#define STAT_SCAN      0x05
#define STAT_OPEN      0x06
#define STAT_NODISC    0x07
#define STAT_RETRY     0x08
#define STAT_ERROR     0x09
#define STAT_FATAL     0x0A
#define STAT_PERI      0x20
#define STAT_TRNS      0x40
#define STAT_WAIT      0x80
#define STAT_REJECT    0xFF




#define MAX_BLOCKS      200
#define MAX_SELECTORS   24
#define MAX_FILES       256

#define MAX_TRACKS      99



#define TRANS_DATA      1
#define TRANS_DATA_DEL  2
#define TRANS_TOC       3
#define TRANS_FINFO_ALL 4
#define TRANS_FINFO_ONE 5
#define TRANS_SUBQ      6
#define TRANS_SUBRW     7
#define TRANS_PUT       8


#define PLAYTYPE_SECTOR 1
#define PLAYTYPE_FILE   2
#define PLAYTYPE_DIR    3
#define PLAYTYPE_SCAN   4

#define SCAN_REVERSE 1u
#define SCAN_AUDIBLE 2u

/* File work owns the numeric bounds. The retained PLAY range is disc-default. */
#define PLAY_RANGE_FILE 0x10
_Static_assert(PLAY_RANGE_FILE > 0 && PLAY_RANGE_FILE <= 255 && !(PLAY_RANGE_FILE & 15),
               "File marker must fit beside the two retained endpoint types");


#define SSCMD_PRINTF   0x0001
#define SSCMD_LISTDISC 0x0002
#define SSCMD_LOADDISC 0x0003
#define SSCMD_CHECK    0x0004
#define SSCMD_UPDATE   0x0005
#define SSCMD_FILERD   0x0006
#define SSCMD_FILEWR   0x0007
#define SSCMD_LISTBIN  0x0008
#define SSCMD_SSAVE    0x0009
#define SSCMD_LSAVE    0x000a
#define SSCMD_LMEMS    0x000b
#define SSCMD_SMEMS    0x000c
#define SSCMD_SAVE_ACK 0x0020
#define SAVE_ACK_VERSION 0x53415631u
#define FILE_ACK_VERSION 0x46494c31u
#define SSCMD_ARCHIVERD 0x0036
#define SSCMD_ARCHIVEWR 0x0037
#define SSCMD_BINDIR   0x0038
#define BIN_DIRECTORY_VERSION 1u
#define BIN_DIRECTORY_ENTRY 0x80000000u
/* Complete UTF-8 leaf including NUL; full request paths stay independently bounded. */
#define CATALOG_NAME_CAPACITY 766u
#define BIN_PATH_CAPACITY 0xf0u
#define BIN_ROOT "/SAROO/BIN"
#define ARCHIVE_IO_VERSION 0x534f5731u
#define MENU_ACK_VERSION 1u
#define SD_OVERLAY_VERSION 4u
#define SD_OVERLAY_REQUEST 0x8000u
#define SSCMD_STARTUP  0x000d
#define SSCMD_SELECT   0x000e
#define SSCMD_FIRSTDISC 0x000f /* Full-width index; checked initial overlay load. */
#define SSCMD_ROMDISC   0x0010 /* Also permits a paired ROM-cart startup profile. */


#define MSF_TO_FAD(m,s,f) ((m * 4500) + (s * 75) + f)


/* Internal XA-presence bit; mask it from file-information replies. */
#define FILE_ATTR_XA 0x01

/* Buffered image layouts. Sector lengths fit below these bits. */
#define BLOCK_RAW_MODE1 0x1000
#define BLOCK_AUDIO     0x2000

typedef struct BLOCK_T
{
	s32 size;
	u32 fad;
	u8 cn;
	u8 fn;
	u8 sm;
	u8 ci;
	struct BLOCK_T *next;
	u8 *data;
} BLOCK;

typedef struct
{
	u32 fad;
	u32 range;
	u8 mode;
	u8 chan;
	u8 smmask;
	u8 cimask;
	u8 fid;
	u8 smval;
	u8 cival;
	u8 c_true;
	u8 c_false;
} FILTER;

typedef struct
{
	u32 reserved; /* Keep the 16-byte ARM partition stride. */
	int numblocks;
	BLOCK *head;
	BLOCK *tail;
} PARTITION;

typedef struct
{
    FIL *fp;
    u32 fad_0, fad_start;
    u16 index_base, sector_size;
    u32 fad_end, file_offset;
    u32 pregap:24, max_index:8;
    u32 postgap:24, mode:8;
}TRACK_INFO;
_Static_assert(sizeof(void*) != 4 || sizeof(TRACK_INFO) == 32, "Unexpected ARM track layout");
/* Zero means absent; otherwise index_base-1 is an offset in the existing pool.
 * Offset2048 may be retained only when no higher index is dereferenced. */
typedef struct
{
    u16 low[2048];
    u8 high[2048];
} SUBINDEX_TABLE;
_Static_assert(sizeof(SUBINDEX_TABLE) == 6144, "Unexpected subindex layout");
extern SUBINDEX_TABLE index_table;

static inline u32 subindex_value(unsigned index)
{
    return index_table.low[index] | ((u32)index_table.high[index] << 16);
}

static inline void subindex_store(unsigned index, u32 fad)
{
    index_table.low[index] = (u16)fad;
    index_table.high[index] = (u8)(fad >> 16);
}

#define TRACK_INDEX_VALUE(tk, offset) subindex_value((unsigned)(tk)->index_base - 1 + (offset))
#define TRACK_SIZE(tk) ((tk)->sector_size)
#define TRACK_CTRL(tk) ((tk)->mode == 3 ? 0x01 : 0x41)

typedef struct
{
	u32 lba;
	u32 size;
	u8  unit;
	u8  gap;
	u8  fid;
	u8  attr;
}FILE_INFO;

typedef struct
{
	u16 cr1;
	u16 cr2;
	u16 cr3;
	u16 cr4;

	u8 block_free;

	// CD接口对应的过滤器.
	u8 cddev_filter;

	// 认证状态
	u8 saturn_auth;
	u8 mpeg_auth;


////// 状态与cdreport
	u32 fad;
	u8 status;
	u8 options;
	u8 repcnt;
	u8 ctrladdr;
	u8 track;
	u8 index;
	u8 iflag;


////// 数据传输类型 ///////////////////////////////////////////
	u8 trans_type;
	// 总传输长度
	int cdwnum;

	// 扇区数据传输
	u8 trans_part_index;    // 要传输哪个分区的数据
	u8 trans_block_start;   /* Sector pool head or file-info table slot. */
	u8 trans_bk;            // GET queued count; PUT remaining count
	u8 trans_block_end;     // Admitted GET/GETDEL sector count
	BLOCK *trans_block;
	u16 trans_size;
	u8 trans_finish;

	u8 last_buffer;

	int sector_size;
	int put_sector_size;
	int actsize;

////// 文件操作 ///////////////////////////////////////////////

	u32 cdir_lba;           // 当前目录的LBA地址
	u32 cdir_size;          /* Exact directory byte length. */
	u8  dir_filter;
	u8  cdir_drend;
	u8  rdir_state;
	u8  scan_count;
	u32 cdir_pfid;          // 当前目录页的文件开始编号
	u16 cdir_pfnum;         // 当前目录页的文件个数
	u8 file_unit, file_gap; /* Reuse the former alignment gap. */
	u32 file_next_unit;     /* First FAD after the current file unit. */

	u32 root_lba;           // 根目录的LBA地址
	u32 root_size;          /* Exact root-directory byte length. */

	FILE_INFO *fi;          /* Native records in the AXI CD metadata area. */


////// ISO相关 ////////////////////////////////////////////////
	int track_num;
	TRACK_INFO *tracks;

	// TOC缓存, 共102项
	u32 *TOC;

	// Subcode缓存
	u8 *SUBH;
	u8 *subcode_buf;
	u8 *subrw_buf;
	u8  has_subrw;
	u8  subrw_wp;
	u8  subrw_rp;
	u8  play_pos_types; /* Two endpoint types in bits 0 through 3, or PLAY_RANGE_FILE. */

	int play_type;
	int play_wait;
	u32 play_fad_start;
	u32 play_fad_end;
	int pause_request;
	u8 max_repeat;
	u8 scan_mode;
	u8 subrw_flags; /* Pending CR4-low R-W loss flag; uses existing padding. */
	u8 subrw_active; /* Worker-owned decode session, separate from queued packs. */
	TRACK_INFO *play_track;

	/* Keep frequently used controls within short load/store offsets. */
	FILTER filter[MAX_SELECTORS];
	PARTITION part[MAX_SELECTORS];
	BLOCK block[MAX_BLOCKS];

	FIL subcode_fp; /* Keep the file object behind the CD controls and tables. */

	/* CR3/CR4 hold the partition byte followed by the 24-bit FAD. */
	u32 fad_search_address;
	u16 fad_search_position;

}CDBLOCK;
_Static_assert(sizeof(void*) != 4 || sizeof(CDBLOCK) == 5056,
               "Unexpected ARM CD state layout");









extern CDBLOCK cdb;
extern TRACK_INFO tracks[MAX_TRACKS];

extern osSemaphoreId_t sem_wait_pause;
extern osSemaphoreId_t sem_wait_disc;

extern int in_isr;

extern int lang_id;
extern int debug_flags;
extern int auto_update;
extern int sector_delay;
extern int sector_delay_force;
extern int play_delay;
extern int play_delay_force;
extern int pend_delay;
extern int pend_delay_force;
extern char mdisc_str[];
extern int next_disc;
extern volatile int mounted_disc;
extern volatile u8 disc_removed;
extern int sort_mode;
extern int category_num;
extern int category_current;
extern int total_disc;


/******************************************************************************/

#define _BUFIO     0x0001
#define _BUFINFO   0x0002
#define _FILEIO    0x0004
#define _CDRV      0x0008
#define _INFO      0x0010
#define _TRANS     0x0020
#define _DEBUG     0x0040
#define _FILTER    0x0080
#define _DTASK     0x0100

#define LOG_MASK_DEFAULT  (_FILEIO | _CDRV | _INFO | _FILTER | _DTASK)

extern int log_mask;

#define SSLOG(mask, fmt, ...)  {if(log_mask&mask) {printk(fmt, ##__VA_ARGS__);}}


/******************************************************************************/

void cdc_cmd_process(void);


void set_report(u8 status);
void set_status(u8 status);

void set_pause_ok(void);
void wait_pause_ok(void);
void disk_task_wakeup(void);
void cdc_delay(int ticks);

BLOCK *find_block(PARTITION *part, int index);
void remove_block(PARTITION *part, int index);

void trans_start(void);
void trans_handle(void);
int handle_diread(void);

BLOCK *alloc_block(void);
void free_block(BLOCK *block);

int filter_sector(TRACK_INFO *track, BLOCK *wblk);


void fs_lock(void);
void invalidate_sector_cache(void);
void fs_unlock(void);


/******************************************************************************/


char *get_token(char **str_in);
char *get_line(u8 *buf, int *pos, int size);

int parse_config(char *fname, char *gameid);


TRACK_INFO *get_track_info(int tn);
void set_drive_position(u32 fad);
u8 track_subindex(const TRACK_INFO *tk, u32 fad);
u32 track_to_fad(u16 track_index);
int fad_to_track(u32 fad);
static inline __attribute__((always_inline)) u32 bswap32(u32 d)
{
	return __builtin_bswap32(d);
}
void init_toc(void);


char *get_category(int id);
int list_bins(int show);
int list_bin_dir(const char *path);
int list_disc(int cid, int show);
int load_disc(int index, int start_save);
int load_pcm(char *fname);
int unload_disc(void);
int outside_play_range(void);
int synchronize_drive(int keep_sector);
int pause_drive(void);
int pause_disc(void);
int get_disc_ip(int index, u8 *ipbuf);

int file_buffer_io(FIL *fp, void *buffer, u32 size, int writing, u32 *count);
int open_savefile(void);
int load_savefile(char *gameid);
int save_archive_io(unsigned device, u32 offset, void *buffer, int length);
int flush_savefile(void);

int load_smems(int id);
int flush_smems(int flag);

void qsort4(void *data, int num, int (*cmp_func)(const void*, const void*));


void gif_decode_init(void);
void gif_decode_timer(void);
void gif_decode_exit(void);


void cover_reset(void);
void cover_init(void);
void load_cover(int index);


/******************************************************************************/


/* Retire unfinished directory metadata before worker ownership is released. */
void invalidate_directory(void);
void publish_open_tray(void);
int finish_read(int valid);

/* Skip the next physical interleave gap after consuming a file sector. */
void advance_file_unit(void);
