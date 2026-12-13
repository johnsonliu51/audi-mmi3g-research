# iAP2 link port

Derived from [DiPlay Iap2LinkEngine.kt](https://github.com/shihabal3amri/DiPlay/blob/24ae1fa52edbe27392a668d4c9e71a32d5691986/shared/src/main/java/com/shilapi/xcertplay/transport/Iap2LinkEngine.kt), GPL-3.0-only. Copyright remains with the original contributors.

The initial C port implemented detection, SYN/ACK negotiation, fragmented input, checksums, control session 10, duplicate acknowledgements, timeout and EAK retransmission, EOF and reset handling. It used a one-packet window and omitted the upstream reorder queue and file-transfer sessions. Callers must retain data pending acknowledgement and copy callback output into a bounded queue without reentering the state machine.
