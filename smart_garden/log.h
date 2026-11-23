// log.h  -  keluaran Serial: baris "EVT;..." untuk kejadian dan "DATA;..." berkala (lihat serial_cmd.h)
#pragma once
#include <stdarg.h>
#include <stdio.h>

static void logEvt(const char* fmt, ...) {
  char buf[192];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Serial.printf("EVT;%lu;%s\n", (unsigned long)halMillis(), buf);
}
