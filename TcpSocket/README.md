# MxonTcpSocket

A building block for one TCP connection. Your program decides when to connect and when to close.

It does not reconnect, and it does not split received data into messages. Use [MxonTcpClient](../TcpClient) for that.

## Contents

| Item | Purpose |
|---|---|
| `MXOn.TcpSocket` | FB for one connection, with the methods `Connect`, `Close`, `Send`, `Receive`, `SendText` and `ReceiveText` |
| `MXOn.TcpError` | Why a connection failed |

Pins and methods are described in the help of MuLiN Creator.

## Example

Declare `socket` (`MXOn.TcpSocket`), `isSent` (BOOL) and `reply` (STRING), and call the FB once every scan.

In ladder, place a `TcpSocket` box for `socket`. Call the `Connect` method once, call `SendText` when `Connected` turns TRUE, and call `ReceiveText` every scan after that.

In C++, in the PRG `Main`:

```cpp
using namespace Main_var;

socket(socket.Connecting, socket.Connected, socket.Sending, socket.Error, socket.ErrorID);
if (!isSent && !socket.Connecting && !socket.Connected && !socket.Error) {
    socket.Connect("192.0.2.10", 5000);
} else if (socket.Connected && !isSent) {
    isSent = socket.SendText("HELLO\r\n");
} else if (socket.Connected && (socket.ReceiveText(reply) > 0)) {
    socket.Close();
}
```

## Uses

No other library.

## Test application

The project contains a test application (`Test/`). It needs a peer program that MXOn uses internally and that is not part of this repository.
