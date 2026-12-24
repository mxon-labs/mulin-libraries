# MuLiN Libraries

Official libraries for [MuLiN](https://www.mxon.co.kr), the PLC platform of MXOn Corporation. Use them in your PLC projects as they are, or read the source to learn how a MuLiN library is made.

## Libraries

| Library | Purpose | Latest version | License |
|---|---|---|---|
| [MxonTcpSocket](TcpSocket) | Open, send on, receive from and close one TCP connection | Not released yet | [MIT](TcpSocket/LICENSE) |
| [MxonTcpClient](TcpClient) | Keep a TCP connection, reconnect, and split received data into messages | Not released yet | [MIT](TcpClient/LICENSE) |
| [MxonModbusTcp](ModbusTcp) | Read and write Modbus TCP servers from your program | Not released yet | [MIT](ModbusTcp/LICENSE) |

`MxonModbusTcp` uses `MxonTcpClient`, and `MxonTcpClient` uses `MxonTcpSocket`.

The packages support Windows PC, Linux PC, and the MXOn devices `top` and `mio`.

## Install

1. Download the package (`.mlz`) of the library from [Releases](https://github.com/mxon-labs/mulin-libraries/releases). Download the libraries it uses as well.
2. In MuLiN Creator, open Library Repository and install the packages.
3. Add the library to your project.

A package works only with a MuLiN Creator that uses the same library ABI. If Creator shows a package as not compatible, use a version of the library made for your Creator.

## Build from source

1. Check out the tag of the version you want, for example `MxonTcpClient-1.0.0`. The `main` branch can need a MuLiN Creator that is not released yet.
2. Build and install the libraries it uses first.
3. Open the project file (`.mcproj`) in MuLiN Creator and export it as a library package.

If you change a library and share it, give it your own library name and namespace. Otherwise it cannot be told apart from the official one.

## License

Each library has its own license, in the `LICENSE` file of its folder. No license is granted for anything outside a folder that has a `LICENSE` file.

## Feedback

Report bugs and request features in [Issues](https://github.com/mxon-labs/mulin-libraries/issues). We do not accept pull requests. To report a vulnerability, see [SECURITY.md](SECURITY.md).
