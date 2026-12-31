//
// Created by Hanno Gödecke on 20.03.24.
//

#pragma once

#include "RNFFilamentAssetWrapper.h"
#include "RNFFilamentBuffer.h"
#include "RNFMaterialInstanceWrapper.h"
#include "RNFMaterialWrapper.h"
#include "RNFReferences.h"
#include "VertexEntity.h"
#include "core/utils/RNFEntityWrapper.h"
#include "jsi/RNFPointerHolder.h"

#include <filament/RenderableManager.h>
#include <filament/TextureSampler.h>
#include <gltfio/TextureProvider.h>

namespace margelo {
using namespace filament;
using namespace gltfio;

class EngineWrapper;

struct DebugVertex {
  math::float3 position;
  uint32_t color;
};

class RenderableManagerImpl {
public:
  explicit RenderableManagerImpl(std::shared_ptr<Engine> engine, std::shared_ptr<Dispatcher> rendererDispatcher)
      : _engine(engine), _rendererDispatcher(rendererDispatcher) {
    _stbProvider = adoptTextureProvider(createStbProvider(_engine.get()));
    _ktx2Provider = adoptTextureProvider(createKtx2Provider(_engine.get()));
  }

public: // Public API
  int getPrimitiveCount(std::shared_ptr<EntityWrapper> entity);
  std::shared_ptr<MaterialInstanceWrapper> getMaterialInstanceAt(std::shared_ptr<EntityWrapper> entity, int index);
  void setMaterialInstanceAt(std::shared_ptr<EntityWrapper> entity, int index, std::shared_ptr<MaterialInstanceWrapper> materialInstance);

  /**
   * Convenience method to apply the given opacity to every material of all the asset's entities.
   * Prefer to use this method over `getMaterialInstanceAt` and `setOpacity` for performance reasons.
   */
  void setAssetEntitiesOpacity(std::shared_ptr<FilamentAssetWrapper> asset, double opacity);

  void setInstanceWrapperEntitiesOpacity(std::shared_ptr<FilamentInstanceWrapper> instanceWrapper, double opacity);

  void setInstanceEntitiesOpacity(FilamentInstance* instance, double opacity);

  /**
   * Creates a texture from a PNG, a JPEG or a KTX2 file. A KTX2 file stays compressed in memory if the device supports it. Its transfer
   * function has to match the given flags.
   */
  Texture* createTextureFromBuffer(std::shared_ptr<FilamentBuffer> buffer, const std::string& textureFlags);

  /**
   * How to read the textures of createTextureFromBuffer. Their mipmaps keep them from flickering when they are small on the screen, and
   * anisotropy keeps them sharp where a surface turns away from the camera.
   */
  static TextureSampler createTextureSampler();

  /**
   * Will select the first material instance from the entity. Will set the baseColorMap parameter to the given textureBuffer.
   */
  void changeMaterialTextureMap(std::shared_ptr<EntityWrapper> entityWrapper, const std::string& materialName,
                                std::shared_ptr<FilamentBuffer> textureBuffer, const std::string& textureFlags = "none");

  void setCastShadow(std::shared_ptr<EntityWrapper> entityWrapper, bool castShadow);

  void setReceiveShadow(std::shared_ptr<EntityWrapper> entityWrapper, bool receiveShadow);

  void setCulling(std::shared_ptr<EntityWrapper> entityWrapper, bool enabled);

  std::shared_ptr<EntityWrapper> createPlane(std::shared_ptr<MaterialWrapper> materialWrapper, double halfExtendX, double halfExtendY,
                                             double halfExtendZ);
  VertexEntity createImageBackground(MaterialInstance* materialInstance);
  void destroyEntity(std::shared_ptr<EntityWrapper> entityWrapper);
  std::shared_ptr<EntityWrapper> createDebugCubeWireframe(float halfExtentX, float halfExtentY, float halfExtentZ,
                                                          std::optional<std::shared_ptr<MaterialWrapper>> materialWrapper,
                                                          std::optional<double> colorHexCode);

  /**
   * Takes an asset, gets the bounding box of all renderable entities and updates the bounding box to be multiplied by the given scale
   * factor.
   */
  void scaleBoundingBox(std::shared_ptr<FilamentAssetWrapper> assetWrapper, double scaleFactor);

  Box getAxisAlignedBoundingBox(std::shared_ptr<EntityWrapper> entityWrapper);

  std::shared_ptr<Engine> getEngine() {
    return _engine;
  }

  size_t getMorphTargetCount(std::shared_ptr<EntityWrapper> entity);
  void setMorphWeights(std::shared_ptr<EntityWrapper> entity, const std::vector<float>& weights, size_t offset);

private:
  std::shared_ptr<TextureProvider> adoptTextureProvider(TextureProvider* provider) {
    // Deleted on the render thread, see the resource loader in EngineImpl.
    return References<TextureProvider>::adoptRef(provider, [engine = _engine, dispatcher = _rendererDispatcher](TextureProvider* ref) {
      dispatcher->runAsync([engine, ref]() { delete ref; });
    });
  }
  // Calls the TextureProviders to start loading the resource
  void startUpdateResourceLoading();
  std::unique_ptr<DebugVertex[]> createCubeVertices(float halfExtentX, float halfExtentY, float halfExtentZ, uint32_t color);

private:
  std::shared_ptr<Engine> _engine;
  std::shared_ptr<Dispatcher> _rendererDispatcher;
  std::shared_ptr<TextureProvider> _stbProvider;
  std::shared_ptr<TextureProvider> _ktx2Provider;
  // Keep a list of all material instances the RenderableManager creates, so we can clean them up when the RenderableManager is
  std::vector<std::shared_ptr<MaterialInstance>> _materialInstances;
  std::vector<std::unique_ptr<DebugVertex[]>> _debugVerticesList;

private:
  constexpr static const char* TAG = "RenderableManagerImpl";
};

} // namespace margelo
