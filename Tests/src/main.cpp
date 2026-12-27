#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <Asset/AssetTypes.h>

int main(int argc, char** argv) {
    Thane::AssetTypes::RegisterEngineTypes();

    return doctest::Context(argc, argv).run();
}
