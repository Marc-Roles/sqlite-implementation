#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

inline uint64_t read_varint(const uint8_t *data, size_t &pos) {
  uint64_t value = 0;
  for (int i = 0; i < 9; i++) {
    uint8_t byte = data[pos++];
    value = (value << 7) | (byte & 0x7F);
    if ((byte & 0x80) == 0) {
      return value;
    }
  }
  return value;
}

inline unsigned short big_endian_bytes_to_short(const uint8_t *buf,
                                                int num_bytes) {
  unsigned short val = 0;
  for (int i = 0; i < num_bytes; i++) {
    val = (val << 8) | buf[i];
  }
  return val;
}

inline size_t serial_type_size(uint64_t serial) {
  if (serial == 0)
    return 0;
  if (serial >= 1 && serial <= 4)
    return serial;
  if (serial == 5)
    return 6;
  if (serial == 6)
    return 8;
  if (serial == 7)
    return 8;
  if (serial == 8 || serial == 9)
    return 0;
  if (serial >= 12 && serial % 2 == 0)
    return (serial - 12) / 2;
  return (serial - 13) / 2;
}

inline std::vector<std::string> read_record(const std::vector<uint8_t> &page,
                                            size_t offset) {
  size_t pos = offset;
  read_varint(page.data(), pos); // size
  read_varint(page.data(), pos); // rowid

  size_t header_start = pos;
  uint64_t header_size = read_varint(page.data(), pos);
  size_t header_end = header_start + header_size;

  std::vector<uint64_t> serial_types;
  while (pos < header_end) {
    serial_types.push_back(read_varint(page.data(), pos));
  }

  std::vector<std::string> columns;
  for (uint64_t serial : serial_types) {
    size_t len = serial_type_size(serial);

    if (serial >= 1 && serial <= 6) {
      columns.push_back(
          std::to_string(big_endian_bytes_to_short(page.data() + pos, len)));
    } else if (serial >= 13 && serial % 2 == 1) {
      std::string text(reinterpret_cast<const char *>(page.data() + pos), len);
      columns.push_back(text);
    } else {
      columns.push_back("");
    }

    pos += len;
  }

  return columns;
}

inline uint16_t read_u16(const std::vector<uint8_t> &buf, size_t off) {
  return (buf[off] << 8) | buf[off + 1];
}

inline std::string to_lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return std::tolower(c); });
  return s;
}
