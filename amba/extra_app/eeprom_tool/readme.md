# eeprom_tool

A CLI utility to dump, inspect, and write EEPROM data.

## Usage

| Command | Description |
| :--- | :--- |
| `eeprom_tool` | Dump EEPROM data to the current working directory if the data is valid (default when no arguments are given). |
| `eeprom_tool -I -i xxxx.bin` | Display EEPROM information for a specific `.bin` file. |
| `eeprom_tool -w -i xxxx.bin` | Write `.bin` data to the EEPROM. |

### Options

* `-I`: Show information only.
* `-w`: Write the input file to the output destination.

## Build

* **Cross-compile:**

  ```bash
  make
  ```

* **x64:**

  ```bash
  make CC=gcc
  ```

## EEPROM Field Table

| Variable Name | Index | JSON Output | Type |
| :--- | :---: | :---: | :--- |
| `TagVersion` | 1 | 1 | num |
| `ProductId` | 2 | 1 | num |
| `VarintId` | 3 | 1 | num |
| `EthernetMacAddress` | 4 | 1 | hex |
| `Signature` | 5 | | hex |
| `SerialNumber` | 6 | 1 | string |
| `MaterialDescription` | 7 | 1 | string |
| `Ctn` | 8 | 1 | string |
| `SapCode` | 9 | 1 | string |
| `Rev` | 10 | 0 | string |
| `TypeCode` | 11 | 0 | num |
| `MinfFwVersion` | 15 | 0 | hex |
| `Platform` | 16 | 0 | string |
| `ProductFamilyName` | 17 | 1 | string |
| `Project` | 18 | 0 | string |
| `MinumumFirmwarevVersion` | 19 | 1 | hex |
| `ManufacturingDate` | 20 | 1 | hex |
| `NumberOfmacs` | 21 | 0 | num |
| `EepromWriteProtectGpio` | 24 | | num |
| `LabelMac` | 31 | 0 | string |
| `UnkonownCode1` | 32 | 0 | hex |
| `OriginalVarintId` | 53 | | num |
| `ReleaseStatus` | 54 | 0 | string |
| `DongleSerialNumber` | 55 | 0 | hex |
| `ManufacturingSignDate` | 56 | 0 | hex |

## Changelog 
v1.0.1
Add Readme Document and version to control program