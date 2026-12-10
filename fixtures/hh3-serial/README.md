# HH3 serial ABI

The stub exports all thirteen Serial_* symbols from the current public
Hollyhock-3 SDK header (packed six-byte mode, uint16_t lengths/counts,
Comm_Status). Duplicate-open is COMM_ALREADY_OPEN=4 in that header, not
3 as in the older wiki example. RX/TX software ring capacities are
4096/1024 bytes. Bare HH3 apps use the stub SCIF interrupt vector;
apps that install their own VBR fall back to foreground pump calls and
must not concurrently own SCIF. No physical line parity/error or cable
behavior is emulated by this ABI. Read of an empty buffer returns
COMM_NO_DATA=1 with count zero. Write is all-or-nothing if space is
insufficient. ClearTX discards queued and FIFO bytes, not bytes already
transmitted. Close(false) drains with a bounded wait; close(true) aborts.
