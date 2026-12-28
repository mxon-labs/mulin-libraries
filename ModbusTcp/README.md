# MxonModbusTcp

Reads and writes a Modbus TCP server when your program asks for it. One connection serves any number of requests, one at a time.

It is a client only. To poll fixed addresses periodically, you can use a Modbus TCP external device in MuLiN Creator without any program.

## Contents

| Item | Purpose | Function codes |
|---|---|---|
| `MXOn.ModbusTcpClientLib` | Keeps the connection and sends the requests | |
| `MXOn.ModbusReadBits` | Reads coils or discrete inputs | 1, 2 |
| `MXOn.ModbusReadRegisters` | Reads holding or input registers | 3, 4 |
| `MXOn.ModbusWriteBits` | Writes coils | 5, 15 |
| `MXOn.ModbusWriteRegisters` | Writes holding registers | 6, 16 |

Pins are described in the help of MuLiN Creator.

## Example

Read 10 holding registers from address 0, again and again. Declare `client` (`MXOn.ModbusTcpClientLib`), `reader` (`MXOn.ModbusReadRegisters`), `isRequested` (BOOL) and `values` (ARRAY[0..9] OF WORD), and call both FBs every scan.

In ladder, place a `ModbusTcpClientLib` box for `client` with `Enable` and `Host` set. In a later network, place a `ModbusReadRegisters` box for `reader` with `client` on `Client`, `values` on `Data` and 10 on `Quantity`. Turn `Trigger` TRUE for each request.

In C++, in the PRG `Main`:

```cpp
using namespace Main_var;

client(true, "192.0.2.10", 502, 5000, 3000, 1000, 2, client.Connected, client.Error, client.ErrorID);
reader(isRequested, 255, MXOn::ModbusRegisterArea::HoldingRegisters, 0, 10, client, values,
       reader.Done, reader.Busy, reader.Error, reader.ErrorID, reader.ExceptionCode);
isRequested = client.Connected && !reader.Done && !reader.Error;
```

## Uses

[MxonTcpClient](../TcpClient), which uses [MxonTcpSocket](../TcpSocket)

## Test application

The project contains a test application (`Test/`). It needs peer programs that MXOn uses internally and that are not part of this repository.
