/* controller/main.c  負責人：D（S5），MPLAB X configuration：ctrl1 / ctrl2 */
#include "../common/system.h"
#include "../common/protocol.h"

void main(void)
{
    system_init();
    /* TODO：依手冊 S5 實作。開機先印一行 SELFTEST。 */
    while (1) {
        /* 主迴圈每圈 ≤ 5 ms；只呼叫各模組的 xxx_task() */
    }
}
