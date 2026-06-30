#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <ios>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "utils.h"

int HEADER = 100;

unsigned short two_be_bytes_to_char(char buffer[]) {
  return (static_cast<unsigned char>(buffer[1]) |
          (static_cast<unsigned char>(buffer[0]) << 8));
}

struct Database {
  std::ifstream file;
  uint16_t page_size;

  Database(const std::string &path) : file(path, std::ios::binary) {
    if (!file) {
      throw std::runtime_error("Failed to open the database file: " + path);
    }
    file.seekg(16);
    uint8_t buf[2];
    file.read(reinterpret_cast<char *>(buf), 2);
    page_size = big_endian_bytes_to_short(buf, 2);
  }

  std::vector<uint8_t> read_page(uint32_t page_number) {
    std::vector<uint8_t> page(page_size);
    file.seekg(static_cast<std::streamoff>(page_number - 1) * page_size);
    file.read(reinterpret_cast<char *>(page.data()), page_size);
    return page;
  }
};

std::vector<std::string> split_ws(const std::string &s) {
  std::vector<std::string> out;
  std::istringstream iss(s);
  std::string word;
  while (iss >> word)
    out.push_back(word);
  return out;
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
    Database db(database_file_path);
    std::vector<uint8_t> page = db.read_page(1);
    uint16_t num_tables =
        big_endian_bytes_to_short(page.data() + HEADER + 3, 2);

    std::cout << "database page size: " << db.page_size << std::endl;
    std::cout << "number of tables: " << num_tables << std::endl;

  } else if (command == ".tables") {
    Database db(database_file_path);
    std::vector<uint8_t> page = db.read_page(1);

    uint64_t num_cells = (page[HEADER + 3] << 8) | page[HEADER + 4];
    for (int i = 0; i < num_cells; i++) {
      size_t ptr = HEADER + 8 + i * 2;
      uint16_t cell_offset = (page[ptr] << 8) | page[ptr + 1];
      std::vector<std::string> cols = read_record(page, cell_offset);
      if (cols[1].starts_with("sqlite_"))
        continue;
      std::cout << cols[1] << " ";
    }
  } else if (to_lower(command).starts_with("select")) {
    // HACK: parse later

    std::vector<std::string> select_command = split_ws(command);

    const std::string table_name = select_command.back();

    Database db(database_file_path);
    std::vector<uint8_t> page = db.read_page(1);

    uint64_t num_cells = read_u16(page, HEADER + 3);

    for (int i = 0; i < num_cells; i++) {
      size_t ptr = HEADER + 8 + i * 2;
      uint16_t cell_offset = read_u16(page, ptr);
      std::vector<std::string> cols = read_record(page, cell_offset);
      if (cols[1] == table_name) {
        std::vector<uint8_t> page = db.read_page(std::stoi(cols[3]));
        uint16_t count = read_u16(page, 3);
        std::cout << count << std::endl;

        break;
      }
    }
  }
  return 0;
}
