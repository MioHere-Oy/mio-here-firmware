#pragma once
#include <stdint.h>
#include <stddef.h>
extern "C" {
void miohere_issuance_begin();
void miohere_issuance_set_time(uint32_t seconds);
bool miohere_issuance_ready();
bool miohere_issuance_requires_recovery();
bool miohere_issuance_usb_byte(uint8_t byte);
size_t miohere_issuance_status(uint8_t* out, size_t capacity);
size_t miohere_recovery_enroll(const uint8_t recovery_public_key[32],const uint8_t credential_id[16],uint8_t* out,size_t capacity);
size_t miohere_recovery_request(uint8_t* out,size_t capacity);
bool miohere_recovery_upload_begin(size_t size,const uint8_t digest[32]);
bool miohere_recovery_upload_chunk(size_t offset,const uint8_t* bytes,size_t size);
bool miohere_recovery_commit();
void miohere_recovery_cancel();
}
