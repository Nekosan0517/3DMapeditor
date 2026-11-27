#include "map/MapOutput.h"
#include <fstream>
#include <iostream>
#include <algorithm> 
#include <vector>    

/**
 * @brief "assets/Images/12.png" のようなパスから "12" の部分を抽出します。
 */
std::string MapOutput::ExtractSpriteNumber(const std::string& spriteFilename) {
    size_t lastSlash = spriteFilename.find_last_of("/\\");
    size_t lastDot = spriteFilename.find_last_of('.');

    if (lastDot == std::string::npos || (lastSlash != std::string::npos && lastDot < lastSlash)) {
        return (lastSlash == std::string::npos) ? spriteFilename : spriteFilename.substr(lastSlash + 1);
    }
    return spriteFilename.substr((lastSlash == std::string::npos) ? 0 : lastSlash + 1, lastDot - ((lastSlash == std::string::npos) ? 0 : lastSlash + 1));
}

/**
 * @brief マップデータをCSV形式でファイルに書き出します。
 */
bool MapOutput::SaveMapToCSV(const std::string& csvFilename, const std::vector<BlockData>& blocks) {
    std::ofstream outputFile(csvFilename);
    if (!outputFile.is_open()) {
        std::cerr << "Error: Could not open file for saving: " << csvFilename << std::endl;
        return false;
    }

    std::vector<BlockData> sortedBlocks = blocks;

    std::sort(sortedBlocks.begin(), sortedBlocks.end(), [](const BlockData& a, const BlockData& b) {
        if (a.layer != b.layer) return a.layer < b.layer;
        if (a.gridY != b.gridY) return a.gridY < b.gridY;
        return a.gridX < b.gridX;
        });

    int mapWidth = 0;
    int mapHeight = 0;
    if (!sortedBlocks.empty()) {
        int maxX = 0;
        int maxY = 0;
        for (const auto& block : sortedBlocks) {
            maxX = (std::max)(maxX, block.gridX);
            maxY = (std::max)(maxY, block.gridY);
        }
        mapWidth = maxX + 1;
        mapHeight = maxY + 1;
    }

    outputFile << "width," << mapWidth << "\n";
    outputFile << "height," << mapHeight << "\n";
    outputFile << "gridX,gridY,spriteNumber,layer\n";

    for (const auto& block : sortedBlocks) {
        std::string spriteNumberStr;

        // [修正] spriteFilenameに応じてCSVに出力するIDを決定
        if (block.spriteFilename.rfind("FLAG:", 0) == 0) {
            spriteNumberStr = "F" + block.spriteFilename.substr(5);
        }
        else if (block.spriteFilename == "assets/Images/Enemy/4.png") {
            // [追加] 4.pngは特別にBとして保存
            spriteNumberStr = "B";
        }
        else if (block.spriteFilename.rfind("assets/Images/Enemy/", 0) == 0) {
            spriteNumberStr = "E" + ExtractSpriteNumber(block.spriteFilename);
        }
        else if (block.spriteFilename.rfind("assets/Images/P.png", 0) == 0) {
            spriteNumberStr = "P";
        }
        else {
            spriteNumberStr = ExtractSpriteNumber(block.spriteFilename);
        }

        outputFile << block.gridX << ","
            << block.gridY << ","
            << spriteNumberStr << ","
            << block.layer << "\n";
    }

    outputFile.close();
    return true;
}