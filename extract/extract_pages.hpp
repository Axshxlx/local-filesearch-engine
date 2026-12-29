#pragma once
#include <filesystem>
#include <unistd.h>
#include <sys/wait.h>
#include <string>
#include <optional>
#include <vector>
#include <iostream>

std::optional<std::vector<std::string>> page_extractor(const std::filesystem::path& filepath);
