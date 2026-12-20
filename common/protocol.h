/* common/protocol.h  PIC Kart communication protocol v4 -- every field is 1 byte
 * Owner: A. Changes must follow the P2 process (Issue -> PR -> approval of everyone affected -> PROTO_VERSION +1 -> reflash all nodes).
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <stdint.h>

#define PROTO_VERSION        4

#define NODE_CAR1            1
#define NODE_CAR2            2
#define NODE_CTRL1           3
#define NODE_CTRL2           4
#define NODE_REF             5

#define RF_CH_CAR1           76
#define RF_CH_CAR2           100
#define RF_ADDR_LEN          5
#define RF_ADDR_CTRL_INIT    { 0xC1, 0x4B, 0x41, 0x52, 0x54 }   /* byte 1 is written first (LSB) */
#define RF_ADDR_REF_INIT     { 0xC2, 0x4B, 0x41, 0x52, 0x54 }
#define RF_PIPE_CTRL         1
#define RF_PIPE_REF          2

#define CTRL_TX_PERIOD_MS    20
#define REF_POLL_PERIOD_MS   25
#define CAR_CTRL_TIMEOUT_MS  300
#define CAR_REF_TIMEOUT_MS   1000
#define CTRL_LINK_TIMEOUT_MS 300
#define REF_LINK_TIMEOUT_MS  500
#define BTN_DEBOUNCE_MS      50
#define RFID_POLL_MS         20
#define ZONE_DEBOUNCE_MS     1000
#define COUNTDOWN_STEP_MS    1000

#define RACE_LAPS            3
#define LAP_MIN_MS           5000
#define CHECKPOINT_COUNT     2       /* a lap needs ZONE_CP1 and ZONE_CP2 passed in order before the finish counts; ZONE_CP3 and ZONE_CP4 are reserved and unused */
#define ITEM_COOLDOWN_MS     2000
#define FX_BOOST_MS          2000    /* provisional, to be adjusted after testing in meeting 3 */
#define FX_SPIN_MS           1000
#define FX_CHAOS_MS          3000
#define PWM_CAP_NORMAL       60      /* %, relative to VBAT_REF_MV */
#define PWM_CAP_BOOST        90      /* provisional */
#define VBAT_REF_MV          7400    /* nominal voltage of two 18650 cells in series */

typedef enum { ITEM_NONE = 0, ITEM_BOOST = 1, ITEM_BANANA = 2, ITEM_CHAOS = 3 } item_t;
typedef enum { RACE_IDLE = 0, RACE_COUNTDOWN = 1, RACE_RUNNING = 2, RACE_FINISHED = 3 } race_state_t;
typedef enum { ZONE_NONE = 0, ZONE_FINISH = 1, ZONE_ITEMBOX = 2, ZONE_TRAP = 3,
               ZONE_CP1 = 4, ZONE_CP2 = 5, ZONE_CP3 = 6, ZONE_CP4 = 7 } zone_t;   /* CP values are consecutive: checkpoint index = z - ZONE_CP1 */

#define FXF_BOOST            0x01
#define FXF_SPIN             0x02
#define FXF_CHAOS            0x04
#define FXF_LINK_LOST        0x80

#define COLOR_OFF            0       /* bit0 red, bit1 green, bit2 blue */
#define COLOR_RED            1
#define COLOR_GREEN          2
#define COLOR_YELLOW         3
#define COLOR_BLUE           4
#define COLOR_PURPLE         5
#define COLOR_CYAN           6
#define COLOR_WHITE          7
#define ITEM_COLOR(i) ((i) == ITEM_BOOST ? COLOR_GREEN : (i) == ITEM_BANANA ? COLOR_YELLOW : \
                       (i) == ITEM_CHAOS ? COLOR_PURPLE : COLOR_OFF)

#define SND_COUNTDOWN        1       /* SD card mp3/000N.mp3 */
#define SND_GO               2
#define SND_ITEM             3
#define SND_WIN              4

#define PKT_CTRL             0x10
#define PKT_CAR_STATUS       0x11
#define PKT_REF_CMD          0x20
#define PKT_CAR_REPORT       0x21

typedef struct {               /* handset -> car (pipe 1), every 20 ms */
    uint8_t type;              /* PKT_CTRL */
    uint8_t seq;               /* +1 for every packet */
    int8_t  throttle;          /* -100..+100, forward is positive; center offset removed, no deadzone applied */
    int8_t  steer;             /* -100..+100, right is positive */
    uint8_t item_presses;      /* running count of item button presses */
} ctrl_pkt_t;

typedef struct {               /* car -> handset (pipe 1 ACK payload) */
    uint8_t type;              /* PKT_CAR_STATUS */
    uint8_t item;              /* item_t */
    uint8_t fx_flags;          /* FXF_* */
    uint8_t lap;               /* 0..RACE_LAPS */
    uint8_t race_state;        /* race_state_t */
    uint8_t cp_passed;         /* number of checkpoints passed in order so far in this race; the handset beeps twice when it changes (v4) */
} car_status_t;

typedef struct {               /* referee -> car (pipe 2), every 50 ms per car */
    uint8_t type;              /* PKT_REF_CMD */
    uint8_t race_id;           /* +1 for every race; the car calls game_reset() when it changes */
    uint8_t race_state;
    uint8_t countdown;         /* 3, 2, 1; 0 in other states */
    uint8_t attack_seq;        /* cycles through 1-255; 0 = not attacked yet in this race */
    uint8_t attack_item;       /* ITEM_BANANA or ITEM_CHAOS */
} ref_cmd_t;

typedef struct {               /* car -> referee (pipe 2 ACK payload) */
    uint8_t type;              /* PKT_CAR_REPORT */
    uint8_t race_id;
    uint8_t lap;
    uint8_t attacks_sent;      /* number of attacks sent so far in this race */
    uint8_t last_attack;       /* ITEM_BANANA or ITEM_CHAOS */
    uint8_t item;
} car_report_t;

#endif
