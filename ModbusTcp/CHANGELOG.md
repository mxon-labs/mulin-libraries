# MxonModbusTcp

Uses `MxonTcpClient` 1.0.0.

## 1.0.0

First release.

- `MXOn.ModbusTcpClientLib`: keeps a connection to a server and sends requests one at a time. Resends a request that gets no response.
- `MXOn.ModbusReadBits`, `MXOn.ModbusReadRegisters`: read coils, discrete inputs, holding registers and input registers (function codes 1 to 4).
- `MXOn.ModbusWriteBits`, `MXOn.ModbusWriteRegisters`: write coils and holding registers (function codes 5, 6, 15 and 16).
