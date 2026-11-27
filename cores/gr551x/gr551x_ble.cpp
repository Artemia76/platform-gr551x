#include "Arduino.h"
#include "gr551x_ble.h"
#include "gr551x_internal.h"

extern "C" {
STACK_HEAP_INIT(heaps_table);
}

static gr551x_ble_handler_t s_handlers[GR551X_BLE_MAX_HANDLERS];
static void (*s_ready_cbs[GR551X_BLE_MAX_HANDLERS])(void);
static volatile int s_ready;
static sdk_err_t s_init_err;

/* Empreinte de l'image (Flash de son début à __gr551x_image_end) : toute nouvelle version la change. */
extern "C" const uint32_t __gr551x_image_end;
#define GR551X_IMAGE_START 0x0101B000u
#define NV_TAG_IMAGE_FP    NV_TAG_APP(0x3F01)
static uint32_t s_image_fp;
static int s_image_changed;

extern "C" uint32_t gr551x_ble_image_fingerprint(void)
{
  if (!s_image_fp) {
    uint32_t h = 2166136261u;
    for (const uint32_t *p = (const uint32_t *)GR551X_IMAGE_START; p < &__gr551x_image_end; p++)
      h = ((h << 5) | (h >> 27)) ^ *p;
    s_image_fp = h ? h : 1;
  }
  return s_image_fp;
}

extern "C" int gr551x_ble_image_changed(void) { return s_image_changed; }

/* Avant ble_stack_init (contexte normal) : l'image a-t-elle changé depuis le dernier démarrage ? */
static void read_image_change(void)
{
  uint32_t fp = gr551x_ble_image_fingerprint(), old = 0;
  uint16_t len = sizeof(old);
  s_image_changed = !(nvds_get(NV_TAG_IMAGE_FP, &len, (uint8_t *)&old) == NVDS_SUCCESS && len == sizeof(old) &&
                      old == fp);
}

/* À l'événement STACK_INIT (liaisons chargées) : marquer les liaisons, puis mémoriser la nouvelle empreinte
 * (après, pour qu'un redémarrage entre les deux ne perde pas l'indication). */
static void apply_image_change(void)
{
  if (!s_image_changed) return;
  ble_gatts_service_changed();
  nvds_put(NV_TAG_IMAGE_FP, sizeof(s_image_fp), (const uint8_t *)&s_image_fp);
}

static void ble_evt_handler(const ble_evt_t *evt)
{
  gr551x_wake_events++;
  gr551x_pstat_ble(evt);
  if (evt->evt_id == BLE_COMMON_EVT_STACK_INIT && !s_ready) {
    s_ready = 1;
    apply_image_change();
    gr551x_boot_step(GR551X_STEP_BLE_READY);
    for (auto cb : s_ready_cbs) if (cb) cb();
  }
  for (auto h : s_handlers) if (h) h(evt);
}

extern "C" int gr551x_ble_add_handler(gr551x_ble_handler_t handler)
{
  for (auto &h : s_handlers) {
    if (h == handler) return 0;
    if (!h) { h = handler; return 0; }
  }
  return -1;
}

extern "C" void gr551x_ble_on_ready(void (*cb)(void))
{
  uint32_t primask = __get_PRIMASK();
  __disable_irq();
  bool now = s_ready;
  if (!now) {
    for (auto &c : s_ready_cbs) if (!c) { c = cb; break; }
  }
  __set_PRIMASK(primask);
  if (now) cb();
}

extern "C" int gr551x_ble_ready(void) { return s_ready; }
extern "C" sdk_err_t gr551x_ble_init_error(void) { return s_init_err; }

extern "C" void gr551x_ble_begin(void)
{
  read_image_change();
  s_init_err = ble_stack_init(ble_evt_handler, &heaps_table);
}

static volatile int s_stopped;

extern "C" void gr551x_ble_stop(void)
{
  s_stopped = 1;
  ble_gap_adv_stop(0);
  for (uint8_t i = 0; i < CFG_MAX_CONNECTIONS; i++) ble_gap_disconnect(i);
}

extern "C" int gr551x_ble_stopped(void) { return s_stopped; }
