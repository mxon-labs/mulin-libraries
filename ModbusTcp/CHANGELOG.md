# ModbusTcp

Uses `TcpClient` 1.0.0.

## 1.0.0

First release.

- `Mxon.ModbusTcpClientLib`: keeps a connection to a server and sends requests one at a time. Resends a request that gets no response.
- `Mxon.ModbusReadBits`, `Mxon.ModbusReadRegisters`: read coils, discrete inputs, holding registers and input registers (function codes 1 to 4).
- `Mxon.ModbusWriteBits`, `Mxon.ModbusWriteRegisters`: write coils and holding registers (function codes 5, 6, 15 and 16).
