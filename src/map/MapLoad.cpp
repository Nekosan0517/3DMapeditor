#include "map/MapLoad.h"
#include "map/Map.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>

/**
 * @brief CSVファイルを1行ずつ読み込み、パースしてマップデータを構築します。
 */
bool MapLoad::LoadMapFromCSV(const std::string& csvFilename) {
    std::ifstream inputFile(csvFilename);
    if (!inputFile.is_open()) {
        Map::Init();
        return false;
    }

    Map::Init();

    std::string line;

    if (!std::getline(inputFile, line)) {
        inputFile.close();
        return true;
    }

    if (line.rfind("width,", 0) == 0) {
        std::getline(inputFile, line);
        std::getline(inputFile, line);
    }
    else {
        inputFile.seekg(0, std::ios::beg);
        std::getline(inputFile, line);
    }

    while (std::getline(inputFile, line)) {
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string cell;
        std::vector<std::string> cells;
        while (std::getline(ss, cell, ',')) {
            cells.push_back(cell);
        }

        if (cells.size() == 4) {
            try {
                int gridX = std::stoi(cells[0]);
                int gridY = std::stoi(cells[1]);
                std::string spriteIdStr = cells[2];
                int layer = std::stoi(cells[3]);
                std::string spriteFilename;

                // [修正] spriteIdStrに応じて内部データ(spriteFilename)を構築
                if (spriteIdStr == "B") {
                    // [追加] Bは特別に4.pngとして読み込む
                    spriteFilename = "assets/Images/Enemy/4.png";
                }
                else if (!spriteIdStr.empty() && spriteIdStr[0] == 'E') {
                    spriteFilename = "assets/Images/Enemy/" + spriteIdStr.substr(1) + ".png";
                }
                else if (!spriteIdStr.empty() && spriteIdStr[0] == 'F') {
                    // "F0" のような文字列を、内部データ形式 "FLAG:0" に変換する
                    spriteFilename = "FLAG:" + spriteIdStr.substr(1);
                }
                else if (spriteIdStr == "P") {
                    spriteFilename = "assets/Images/P.png";
                }
                else {
                    spriteFilename = "assets/Images/" + spriteIdStr + ".png";
                }

                Map::AddBlock(gridX, gridY, spriteFilename, layer);
            }
            catch (const std::exception& e) { /* ... */ }
        }
    }

    inputFile.close();
    return true;
}