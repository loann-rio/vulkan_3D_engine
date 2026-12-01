#pragma once
#include <memory>
#include <filesystem>

class Device;
class TextureObject;
struct DecodedImage;
struct DecodedCubemap;

class TextureAssetLoader {
public:

    static DecodedImage load(
        Device& device, 
        const std::filesystem::path& path,
        bool useMipmap
    );

    static DecodedCubemap loadCubemap(
        Device& device,
        const std::filesystem::path& path
    );
   
    static std::unique_ptr<TextureObject> loadFromDecoded(
        Device& device, 
        const DecodedImage& img, 
        bool useMipmap, 
        bool srgb
    );

    static std::unique_ptr<TextureObject> loadFromDecoded(
        Device& device, 
        const DecodedCubemap& cube, 
        bool srgb
    );

private:
 
    static DecodedImage load2D(
        Device& device,
        const std::filesystem::path& path,
        bool useMipmap
    );

    static DecodedImage loadHDR(
        Device& device,
        const std::filesystem::path& path,
        bool useMipmap
    );

    static DecodedImage loadKTX(
        Device& device,
        const std::filesystem::path& path,
        bool useMipmap
    );

    static DecodedImage loadKTX2(
        Device& device,
        const std::filesystem::path& path,
        bool useMipmap
    );
  
    static DecodedCubemap loadCubemapFromDir(
        Device& device, 
        const std::filesystem::path& directoryPath
    );


};

