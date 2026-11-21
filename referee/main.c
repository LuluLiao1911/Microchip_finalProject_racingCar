/* referee/main.c  負責人：A（S6），MPLAB X configuration：ref */
#include "../common/system.h"
#include "../common/protocol.h"

void main(void)
{
    system_init();
    /* TODO：依手冊 S6 實作。開機先印一行 SELFTEST。 */
    while (1) {
        /* 主迴圈每圈 ≤ 5 ms；只呼叫各模組的 xxx_task() */
    }
}
