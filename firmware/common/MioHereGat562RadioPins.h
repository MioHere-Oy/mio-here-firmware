#pragma once
// GAT562 manufacturer documents RAK4631-compatible internal radio wiring.
// These are nRF GPIO numbers (P1.n = 32+n), not the module's pad numbers.
#define GAT562_LORA_SCK 43
#define GAT562_LORA_MOSI 44
#define GAT562_LORA_MISO 45
#define P_LORA_NSS 42
#define P_LORA_SCLK GAT562_LORA_SCK
#define P_LORA_MOSI GAT562_LORA_MOSI
#define P_LORA_MISO GAT562_LORA_MISO
#define P_LORA_RESET 38
#define P_LORA_BUSY 46
#define P_LORA_DIO_1 47
#define SX126X_POWER_EN 37
#define SX126X_DIO2_AS_RF_SWITCH true
#define SX126X_DIO3_TCXO_VOLTAGE 1.8f
