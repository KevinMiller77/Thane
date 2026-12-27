#pragma once

#include <Actions/ActionEvent.h>
#include <Actions/ActionInput.h>
#include <Actions/ActionMoments.h>
#include <Actions/Actions.h>
#include <Actions/ActionSet.h>

#include <Asset/Asset.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetHandle.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/FontAsset.h>
#include <Asset/ShaderAsset.h>
#include <Asset/Sprite.h>
#include <Asset/TextureAsset.h>
#include <Asset/TextureCubeAsset.h>
#include <Asset/TileMap.h>
#include <Asset/TileSet.h>

#include <Audio/AudioCore.h>

#include <Core/PlatformInfo.h>
#include <Core/FileDialog.h>
#include <Core/Layer.h>
#include <Core/AppState.h>
#include <Core/AppStates.h>
#include <Core/Application.h>
#include <Core/Window.h>
#include <Core/InputSettings.h>
#include <Core/ProjectSettings.h>
#include <Core/VFS.h>
#include <Core/Ref.h>
#include <Core/EngineAssets.h>

#include <Debugging/Instrumentor.h>
#include <Debugging/PathOutlines.h>
#include <Debugging/ShapeOutlines.h>

#include <Dialogue/Dialogue.h>
#include <Dialogue/Dialogues.h>
#include <Dialogue/Talk.h>

#include <Events/Event.h>
#include <Events/EventListener.h>
#include <Events/Events.h>
#include <Events/InputCodes.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Events/Listener.h>
#include <Events/MouseEvent.h>
#include <Events/WindowEvent.h>

#include <Storage/KnownVariable.h>
#include <Storage/Saves.h>
#include <Storage/Storage.h>
#include <Storage/StorageSnapshot.h>
#include <Storage/Variables.h>

#include <Tables/DataTable.h>
#include <Tables/RowRef.h>
#include <Tables/Tables.h>

#include <Text/Languages.h>
#include <Text/Text.h>
#include <Text/TextTable.h>

#include <Utils/Timer.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/GUID.h>
#include <Utils/Random.h>

#include <Math/Math.h>
#include <Math/Direction.h>

#include <Graphics/Buffer.h>
#include <Graphics/Shader.h>
#include <Graphics/ShaderNames.h>
#include <Graphics/Texture.h>
#include <Graphics/RendererConfig.h>
#include <Graphics/Renderer.h>
#include <Graphics/Renderer2D.h>
#include <Graphics/Camera.h>
#include <Graphics/EditorCamera.h>
#include <Graphics/Framebuffer.h>
#include <Graphics/Font.h>

#include <Motion/Ease.h>
#include <Motion/MoveOptions.h>
#include <Motion/Path.h>
#include <Motion/PathComponent.h>
#include <Motion/SpeedChanges.h>
#include <Motion/TimedCalls.h>
#include <Motion/TimeHandle.h>

#include <Physics/ColliderComponent2D.h>
#include <Physics/CollisionTags.h>
#include <Physics/Contact2D.h>
#include <Physics/MoverComponent2D.h>
#include <Physics/PhysicsWorld2D.h>
#include <Physics/Query2D.h>
#include <Physics/SpriteColliderComponent.h>
#include <Physics/TileMapColliderComponent.h>

#include <Prompts/InputPrompts.h>
#include <Prompts/PromptSet.h>

#include <UI/Bar.h>
#include <UI/Button.h>
#include <UI/Choice.h>
#include <UI/Column.h>
#include <UI/Grid.h>
#include <UI/Label.h>
#include <UI/List.h>
#include <UI/Live.h>
#include <UI/Look.h>
#include <UI/Panel.h>
#include <UI/Picture.h>
#include <UI/Place.h>
#include <UI/Row.h>
#include <UI/Screen.h>
#include <UI/ScreenMotion.h>
#include <UI/Scroll.h>
#include <UI/ScrollArea.h>
#include <UI/Size.h>
#include <UI/Slider.h>
#include <UI/Space.h>
#include <UI/Toggle.h>
#include <UI/UISettings.h>
#include <UI/UIStyle.h>
#include <UI/Widget.h>
#include <UI/WidgetAnimation.h>

#include <Animation/Flipbook.h>
#include <Animation/AnimSequence.h>
#include <Animation/AnimSet.h>
#include <Animation/AnimStateMachine.h>
#include <Animation/AnimInstance.h>

#include <Scene/ComponentTypes.h>
#include <Scene/EntityTypes.h>
#include <Scene/OwnedFunction.h>
#include <Scene/PersistentComponent.h>
#include <Scene/Scene.h>
#include <Scene/SceneAsset.h>
#include <Scene/SceneEntry.h>
#include <Scene/SceneEvents.h>
#include <Scene/SceneFunction.h>
#include <Scene/Scenes.h>
#include <Scene/SceneSerializer.h>
#include <Scene/SceneTransition.h>
#include <Scene/FadeTransition.h>
#include <Scene/NativeScript.h>
#include <Scene/ScriptTypes.h>
#include <Scene/RegisterTypes.h>
#include <Storage/Renames.h>
#include <Scene/Components.h>

#include <ext/imgui/imgui.h>
#include <ext/imgui/imgui_internal.h>

