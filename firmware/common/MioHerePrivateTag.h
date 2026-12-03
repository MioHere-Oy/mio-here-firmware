#pragma once
#include "ihere/security/private_tag_protocol.hpp"
extern "C" {
void miohere_private_transport_key(uint8_t out[16]);
bool miohere_private_encode(const uint8_t* local,size_t size,const char* tag,
                           const uint8_t expected_sender[8],uint8_t* wire,
                           size_t capacity,size_t* written,
                           uint8_t* previous,size_t* previous_written);
bool miohere_private_decode(const uint8_t* wire,size_t size,
                           const ihere::security::PrivateTagName* tags,size_t count,
                           ihere::security::PrivateTagDecoded* out);
}
