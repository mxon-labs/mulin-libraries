# MxonTcpClient

Keeps a TCP connection to one server. It reconnects when the connection is lost, and splits received data into messages.

It handles bytes and strings only. Use the `TO_BYTES` and `FROM_BYTES` instructions to convert other types. It cannot accept connections as a server.

## Contents

| Item | Purpose |
|---|---|
| `MXOn.TcpClientLib` | FB for one connection, with the methods `Send` and `Receive` |
| `MXOn.TcpFrameMode` | How received data is split into messages |

Pins and methods are described in the help of MuLiN Creator.

## Example

Receive lines that end with CR LF, for example from a barcode reader. Declare `client` (`MXOn.TcpClientLib`) and `barcode` (STRING), and call the FB once every scan.

In ladder, place a `TcpClientLib` box for `client`. Set `Enable` to TRUE, `Host` and `Port` to the address of the reader, and `FrameMode` to `TcpFrameMode#ToTerminator`. Copy `RxText` when `NewData` is TRUE.

In C++, in the PRG `Main`:

```cpp
using namespace Main_var;

client(true, "192.0.2.10", 5000, 5000, 3000, false, "", MXOn::TcpFrameMode::ToTerminator, "\r\n", 1,
       client.Connected, client.Sending, client.TxDone, client.Error, client.ErrorID, client.NewData, client.RxText, client.RxLength);
if (client.NewData) {
    barcode = client.RxText;
}
```

## Uses

[MxonTcpSocket](../TcpSocket)

## Test application

The project contains a test application (`Test/`). It needs a peer program that MXOn uses internally and that is not part of this repository.
