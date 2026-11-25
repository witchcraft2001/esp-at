/*
 * SprinterESP: serialise the transparent-transmission buffer of the AT core.
 *
 * The closed AT core (components/at/lib/libesp8266_at_core.a, ESP8266
 * 6cdf453; release/v2.3.0.0_esp8266 core 2522d50 has the same code) moves
 * data from the UART to the socket like this in passthrough mode
 * (AT+CIPMODE=1, AT+CIPSEND):
 *
 *   at_recv_task (priority 6) gathers UART bytes and cuts a packet either
 *   after 20 ms of silence or as soon as 1460 bytes are gathered, calling
 *   at_transparent_transmit_preprocess(data, len) for it.
 *
 *   at_transparent_transmit_preprocess copies the packet to the START of
 *   one buffer (s_at_transmit_buffer, a single malloc(2920)) and queues
 *   {len, that same pointer} to at_process_queue (20 entries).
 *
 *   at_process_task (priority 4) takes the message and calls
 *   at_transparent_transmit(ptr, len), which copies the data only inside
 *   lwip_sendto()/lwip_send().
 *
 * The silence path waits until the previous packet has been handed over,
 * but the 1460-byte path does not.  When a second packet is cut before the
 * process task has copied the first one (the process task waits in the
 * socket send while Wi-Fi stalls, and the receive task, which has the
 * higher priority, then drains the UART backlog), the memcpy of the second
 * packet overwrites the first: the first is sent with its own length and
 * the second one's content, then the second is sent again.  Seen on the
 * SprinterESP card as a lost packet followed by a doubled one after a
 * 0.7..1.8 s send stall.
 *
 * Fix: one token for the shared buffer.  The preprocess wrapper takes it
 * before the core copies a packet into the buffer; the transmit wrapper
 * gives it back once the socket send has copied the data out.  Every packet
 * message the preprocess queues is processed by exactly one transmit call
 * (the core never resets at_process_queue), so the token always comes back.
 * While the token is out the receive task waits, stops reading the UART
 * and the RTS flow control stops the host: data is delayed, never
 * overwritten.
 *
 * Both functions live in at_ipCmd.c.obj and are called only from
 * at_port.c.obj, so the linker's --wrap reaches every call
 * (main/CMakeLists.txt).
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

int32_t __real_at_transparent_transmit_preprocess(uint8_t *data, int32_t len);
int32_t __real_at_transparent_transmit(uint8_t *data, int32_t len);

/*
 * Empty = a packet message is outstanding (the buffer is in use).  Created
 * empty by the first packet, which owns the token from then on.
 */
static SemaphoreHandle_t s_tx_buffer_token = NULL;
static bool s_tx_token_failed = false;

/* Called only by at_recv_task: the lazy creation has a single caller. */
int32_t __wrap_at_transparent_transmit_preprocess(uint8_t *data, int32_t len)
{
    /*
     * Same tests as the core: "+++" alone ends passthrough and len 0 does
     * nothing; neither queues a packet, so neither takes the token.
     */
    if ((len == 0) || ((len == 3) && (memcmp(data, "+++", 3) == 0))) {
        return __real_at_transparent_transmit_preprocess(data, len);
    }

    if (s_tx_buffer_token == NULL) {
        if (!s_tx_token_failed) {
            s_tx_buffer_token = xSemaphoreCreateBinary();
        }
        if (s_tx_buffer_token == NULL) {
            /*
             * No memory: keep the core's own behaviour for good (a token
             * created later would not know the packets already queued).
             */
            s_tx_token_failed = true;
            return __real_at_transparent_transmit_preprocess(data, len);
        }
    } else {
        xSemaphoreTake(s_tx_buffer_token, portMAX_DELAY);
    }

    return __real_at_transparent_transmit_preprocess(data, len);
}

/* Called only by at_process_task, once per queued packet message. */
int32_t __wrap_at_transparent_transmit(uint8_t *data, int32_t len)
{
    int32_t ret = __real_at_transparent_transmit(data, len);

    if (s_tx_buffer_token != NULL) {
        xSemaphoreGive(s_tx_buffer_token);
    }

    return ret;
}
