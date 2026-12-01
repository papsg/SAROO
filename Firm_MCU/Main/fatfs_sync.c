/* One volume, mounted by the running MCU App after the kernel starts. */
#include "cmsis_os2.h"
#include "ff.h"

static osMutexId_t volume_mutex;

int ff_mutex_create(int vol)
{
    if (vol != 0 || volume_mutex) return 0;
    const osMutexAttr_t attr = {.name = "fatfs", .attr_bits = osMutexPrioInherit};
    volume_mutex = osMutexNew(&attr);
    return volume_mutex != NULL;
}

void ff_mutex_delete(int vol)
{
    if (vol == 0 && volume_mutex) {
        osMutexDelete(volume_mutex);
        volume_mutex = NULL;
    }
}

int ff_mutex_take(int vol)
{
    return vol == 0 && volume_mutex &&
           osMutexAcquire(volume_mutex, FF_FS_TIMEOUT) == osOK;
}

void ff_mutex_give(int vol)
{
    if (vol == 0 && volume_mutex) osMutexRelease(volume_mutex);
}
