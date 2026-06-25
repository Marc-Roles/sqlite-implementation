#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

int HEADER = 100;

unsigned short two_be_bytes_to_char(char buffer[]) {
  return (static_cast<unsigned char>(buffer[1]) |
          (static_cast<unsigned char>(buffer[0]) << 8));
}

uint64_t read_varint(const uint8_t *data, size_t &pos) {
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

size_t serial_type_size(uint64_t serial) {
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

std::vector<std::string> read_record(const std::vector<uint8_t> &page,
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

    if (serial >= 13 && serial % 2 == 1) {
      std::string text(reinterpret_cast<const char *>(page.data() + pos), len);
      columns.push_back(text);
    } else {
      columns.push_back("");
    }

    pos += len;
  }

  return columns;
}

int main(int argc, char *argv[]) {
  // Flush after every std::cout / std::cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  // You can use print statements as follows for debugging, they'll be visible
  // when running tests.
  // std::cerr << "Logs from your program will appear here" << std::endl;

  if (argc != 3) {
    std::cerr << "Expected two arguments" << std::endl;
    return 1;
  }

  std::string database_file_path = argv[1];
  std::string command = argv[2];

  // INFO: Db information
  if (command == ".dbinfo") {
    std::ifstream database_file(database_file_path, std::ios::binary);
    if (!database_file) {
      std::cerr << "Failed to open the database file" << std::endl;
      return 1;
    }

    database_file.seekg(16); // Skip the first 16 bytes of the header

    char buffer[2];
    database_file.read(buffer, 2);

    unsigned short page_size = two_be_bytes_to_char(buffer);

    std::cout << "database page size: " << page_size << std::endl;

    database_file.seekg(HEADER + 3);
    database_file.read(buffer, 2);

    unsigned short num_of_tables = two_be_bytes_to_char(buffer);

    std::cout << "number of tables: " << num_of_tables << std::endl;
  } else if (command == ".tables") {
    // TODO: tables
    std::ifstream database_file(database_file_path, std::ios::binary);
    if (!database_file) {
      std::cerr << "Failed to open the database file" << std::endl;
      return 1;
    }

    char buffer[2];

    database_file.seekg(16); // Skip the first 16 bytes of the header
    database_file.read(buffer, 2);
    unsigned short page_size = two_be_bytes_to_char(buffer);

    std::vector<uint8_t> page(page_size);
    database_file.seekg(0);
    database_file.read(reinterpret_cast<char *>(page.data()), page_size);

    uint64_t num_cells = (page[HEADER + 3] << 8) | page[HEADER + 4];
    for (int i = 0; i < num_cells; i++) {
      size_t ptr = HEADER + 8 + i * 2;
      uint16_t cell_offset = (page[ptr] << 8) | page[ptr + 1];
      std::vector<std::string> cols = read_record(page, cell_offset);
      if (cols[1].starts_with("sqlite_"))
        continue;
      std::cout << cols[1] << " ";
    }
  }

  return 0;
}
