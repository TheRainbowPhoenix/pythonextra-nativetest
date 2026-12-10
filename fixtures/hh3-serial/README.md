# HH3 serial ABI
The stub exports all thirteen Serial_* symbols from the public HH3 SDK.
Settings are packed six bytes, lengths/counts uint16_t. OS 02.01.7002
reference shows duplicate open returns 3, bad mode 4, closed read/write
3, and a 255-byte usable TX and 1023-byte usable RX ring. The public
header's COMM_ALREADY_OPEN label (4) differs from this OS behavior.
Serial_IsOpen is deliberately a boolean (1 open, 0 closed), following
the supplied HH3 documentation; the older OS syscall returns 3 closed.
Close is idempotent and abort resets the FIFO. Empty reads return 1 with
count zero. ClearTX discards software-queued bytes; already queued
hardware FIFO bytes may still drain. ReadSingle/Peek and buffered writes
follow the reference capacities. Unbuffered write drains and sends one
byte using the hardware FIFO. Closed or invalid arguments are checked.
Bare HH3 apps use the stub SCIF interrupt vector; apps that install
their own VBR fall back to foreground pump calls and must not concurrently
own SCIF. No physical line parity/error or cable behavior is emulated.
