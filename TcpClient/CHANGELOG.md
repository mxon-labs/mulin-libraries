# TcpClient

Uses `TcpSocket` 1.0.0.

## 1.0.0

First release.

- `Mxon.TcpClientLib`: keeps a connection to a server and reconnects when it is lost. Sends and receives byte arrays and strings.
- `Mxon.TcpFrameMode`: how received data is split into messages. As it arrives, up to a terminator, or by fixed length.
