cmake_minimum_required(VERSION 3.24)

# The one place where the version is set. A release tag must match it.
project(DesktopCompanion VERSION 0.9.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

option(DESKTOP_COMPANION_BUILD_TESTS "Build the behaviour-engine tests" ON)
option(DESKTOP_COMPANION_BUILD_TOOLS "Build the character preview tool" OFF)

set(DESKTOP_COMPANION_QT_COMPONENTS Core Gui Network Qml Quick Widgets)

# QQuickRhiItem, which hosts the character renderer, was introduced in 6.7.
find_package(Qt6 6.7 REQUIRED COMPONENTS ${DESKTOP_COMPANION_QT_COMPONENTS})
if(Qt6_VERSION VERSION_GREATER_EQUAL 6.10)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
endif()

qt_standard_project_setup(REQUIRES 6.7)
qt_policy(SET QTP0004 NEW)

set(DESKTOP_COMPANION_CHARACTER_SOURCES
    src/character/RedrawGate.cpp
    src/character/RedrawGate.h
    src/character/RobotAnimator.cpp
    src/character/RobotAnimator.h
    src/character/RobotItem.cpp
    src/character/RobotItem.h
    src/character/RobotMath.h
    src/character/RobotRig.cpp
    src/character/RobotRig.h
)

# The optional assistant. Knows nothing about windows or the robot himself.
set(DESKTOP_COMPANION_ASSISTANT_SOURCES
    src/assistant/Assistant.cpp
    src/assistant/Assistant.h
    src/assistant/AssistantMemory.cpp
    src/assistant/AssistantMemory.h
    src/assistant/AssistantProvider.cpp
    src/assistant/AssistantProvider.h
    src/assistant/AssistantTypes.h
    src/assistant/ClaudeProvider.cpp
    src/assistant/ClaudeProvider.h
    src/assistant/LocalProvider.cpp
    src/assistant/LocalProvider.h
    src/assistant/OpenAiProvider.cpp
    src/assistant/OpenAiProvider.h
    src/assistant/SseDecoder.h
    src/assistant/ToolBox.cpp
    src/assistant/ToolBox.h
)

# Mesh and shaders are generated ahead of time; see
# assets/character/robot/build_mesh.py and scripts/bake-shaders.ps1.
function(desktop_companion_add_character target)
    target_sources(${target} PRIVATE ${DESKTOP_COMPANION_CHARACTER_SOURCES})
    target_include_directories(${target} PRIVATE src src/character)
    target_link_libraries(${target} PRIVATE Qt6::GuiPrivate Qt6::Quick)
    qt_add_resources(${target} "robot_shaders"
        PREFIX "/robot"
        BASE src/character/shaders
        FILES
            src/character/shaders/robot.vert.qsb
            src/character/shaders/robot.frag.qsb
            src/character/shaders/ink.vert.qsb
            src/character/shaders/ink.frag.qsb
            src/character/shaders/fx.vert.qsb
            src/character/shaders/fx.frag.qsb
    )
    qt_add_resources(${target} "robot_mesh"
        PREFIX "/robot"
        BASE assets/character/robot
        FILES assets/character/robot/robot.mesh
    )
endfunction()

qt_add_executable(DesktopCompanion
    WIN32
    src/main.cpp
    src/app/AboutDialog.cpp
    src/app/AboutDialog.h
    src/app/AssistantController.cpp
    src/app/AssistantController.h
    src/app/AssistantSettings.cpp
    src/app/AssistantSettings.h
    src/app/AssistantSettingsDialog.cpp
    src/app/AssistantSettingsDialog.h
    src/app/ChatWindow.cpp
    src/app/ChatWindow.h
    src/app/CompanionController.cpp
    src/app/CompanionController.h
    src/app/DropController.cpp
    src/app/DropController.h
    src/app/InputRegionController.cpp
    src/app/InputRegionController.h
    src/app/SettingsDialog.cpp
    src/app/SettingsDialog.h
    src/app/Theme.cpp
    src/app/Theme.h
    src/app/TrayController.cpp
    src/app/TrayController.h
    src/app/VoiceInput.cpp
    src/app/VoiceInput.h
    src/app/WelcomeDialog.cpp
    src/app/WelcomeDialog.h
    src/app/WindowPlacementController.cpp
    src/app/WindowPlacementController.h
    src/animation/AnimationClip.h
    src/animation/AnimationController.cpp
    src/animation/AnimationController.h
    src/behavior/ActionCatalog.h
    src/behavior/BehaviorEngine.cpp
    src/behavior/BehaviorEngine.h
    src/behavior/CompanionState.h
    src/core/AppAwareness.cpp
    src/core/AppAwareness.h
    src/core/CompanionConfig.h
    src/core/DropPhysics.cpp
    src/core/DropPhysics.h
    src/core/HopTravel.h
    src/core/PowerWatcher.h
    src/core/Preferences.cpp
    src/core/Preferences.h
    src/core/TypingDetector.cpp
    src/core/TypingDetector.h
    src/core/SessionRecovery.cpp
    src/core/SessionRecovery.h
    src/core/StructuredLogger.cpp
    src/core/StructuredLogger.h
    src/core/WindowPlacementPolicy.cpp
    src/core/WindowPlacementPolicy.h
    src/platform/AutoStart.cpp
    src/platform/AutoStart.h
    src/platform/GlobalShortcut.cpp
    src/platform/GlobalShortcut.h
    src/platform/Microphone.cpp
    src/platform/Microphone.h
    src/platform/SecretStore.cpp
    src/platform/SecretStore.h
    src/platform/SingleInstance.cpp
    src/platform/SingleInstance.h
    src/platform/Speaker.cpp
    src/platform/Speaker.h
    src/platform/SystemActivityMonitor.cpp
    src/platform/SystemActivityMonitor.h
    src/platform/SystemSignals.cpp
    src/platform/SystemSignals.h
    src/platform/SystemStateMonitor.cpp
    src/platform/SystemStateMonitor.h
    src/platform/WindowInput.cpp
    src/platform/WindowInput.h
)

if(WIN32)
    target_sources(DesktopCompanion PRIVATE
        src/platform/windows/WindowsActivityMonitor.cpp
        src/platform/windows/WindowsActivityMonitor.h
        src/platform/windows/WindowsSingleInstance.cpp
        src/platform/windows/WindowsSystemSignals.cpp
        src/platform/windows/WindowsSystemSignals.h
        src/platform/windows/WindowsSystemStateMonitor.cpp
        src/platform/windows/WindowsSystemStateMonitor.h
        src/platform/windows/WindowsWindowInput.cpp
    )
    target_link_libraries(DesktopCompanion PRIVATE Wtsapi32 Dwmapi Shell32 Advapi32 Ole32 Sapi Winmm)

    # Icon, name and version as shown by Windows.
    enable_language(RC)
    configure_file(packaging/DesktopCompanion.rc.in DesktopCompanion.rc @ONLY)
    target_sources(DesktopCompanion PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/DesktopCompanion.rc")
endif()
target_compile_definitions(DesktopCompanion PRIVATE DESKTOP_COMPANION_VERSION="${PROJECT_VERSION}")
qt_add_resources(DesktopCompanion "app_documents" PREFIX "/" FILES docs/PRIVACY.md)

set(DESKTOP_COMPANION_QML_FILES
    qml/Main.qml
    qml/components/CharacterView.qml
    qml/components/CharacterRobot.qml
    qml/components/Character2DPrototype.qml
    qml/components/RobotPlaceholder.qml
)
set(DESKTOP_COMPANION_RESOURCE_FILES
    assets/character/2d/robot-six-poses.png
)

qt_add_qml_module(DesktopCompanion
    URI DesktopCompanion
    VERSION 1.0
    QML_FILES ${DESKTOP_COMPANION_QML_FILES}
    RESOURCES ${DESKTOP_COMPANION_RESOURCE_FILES}
)

desktop_companion_add_character(DesktopCompanion)
target_sources(DesktopCompanion PRIVATE ${DESKTOP_COMPANION_ASSISTANT_SOURCES})
target_include_directories(DesktopCompanion PRIVATE src)

target_link_libraries(DesktopCompanion PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::Widgets
)

if(MSVC)
    target_compile_options(DesktopCompanion PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(DesktopCompanion PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS DesktopCompanion
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)

if(DESKTOP_COMPANION_BUILD_TOOLS)
    qt_add_executable(RobotPreview tools/RobotPreview.cpp)
    desktop_companion_add_character(RobotPreview)
endif()

if(DESKTOP_COMPANION_BUILD_TESTS)
    enable_testing()
    add_executable(BehaviorEngineTests
        tests/BehaviorEngineTests.cpp
        src/behavior/BehaviorEngine.cpp
    )
    target_include_directories(BehaviorEngineTests PRIVATE src)
    add_test(NAME BehaviorEngineTests COMMAND BehaviorEngineTests)

    add_executable(BehaviorRoutineTests
        tests/BehaviorRoutineTests.cpp
        src/behavior/BehaviorEngine.cpp
        src/core/AppAwareness.cpp
        src/core/DropPhysics.cpp
        src/core/TypingDetector.cpp
    )
    target_include_directories(BehaviorRoutineTests PRIVATE src)
    add_test(NAME BehaviorRoutineTests COMMAND BehaviorRoutineTests)

    add_executable(AnimationControllerTests
        tests/AnimationControllerTests.cpp
        src/animation/AnimationController.cpp
        src/animation/AnimationController.h
        src/animation/AnimationClip.h
    )
    target_include_directories(AnimationControllerTests PRIVATE src)
    add_test(NAME AnimationControllerTests COMMAND AnimationControllerTests)

    add_executable(RobotAnimatorTests
        tests/RobotAnimatorTests.cpp
        src/character/RedrawGate.cpp
        src/character/RobotAnimator.cpp
        src/character/RobotRig.cpp
    )
    target_include_directories(RobotAnimatorTests PRIVATE src)
    add_test(NAME RobotAnimatorTests COMMAND RobotAnimatorTests)

    add_executable(WindowPlacementPolicyTests
        tests/WindowPlacementPolicyTests.cpp
        src/core/WindowPlacementPolicy.cpp
    )
    target_include_directories(WindowPlacementPolicyTests PRIVATE src)
    add_test(NAME WindowPlacementPolicyTests COMMAND WindowPlacementPolicyTests)

    add_executable(ReliabilityTests
        tests/ReliabilityTests.cpp
        src/core/SessionRecovery.cpp
        src/core/SessionRecovery.h
        src/core/StructuredLogger.cpp
        src/core/StructuredLogger.h
    )
    target_include_directories(ReliabilityTests PRIVATE src)
    target_link_libraries(ReliabilityTests PRIVATE Qt6::Core)
    add_test(NAME ReliabilityTests COMMAND ReliabilityTests)

    add_executable(AssistantTests tests/AssistantTests.cpp ${DESKTOP_COMPANION_ASSISTANT_SOURCES})
    target_include_directories(AssistantTests PRIVATE src)
    target_link_libraries(AssistantTests PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME AssistantTests COMMAND AssistantTests)

    if(WIN32)
        add_executable(DesktopIntegrationTests
            tests/DesktopIntegrationTests.cpp
            src/platform/AutoStart.cpp
            src/platform/AutoStart.h
            src/platform/SecretStore.cpp
            src/platform/SecretStore.h
            src/platform/SingleInstance.h
            src/platform/windows/WindowsSingleInstance.cpp
        )
        target_include_directories(DesktopIntegrationTests PRIVATE src)
        target_link_libraries(DesktopIntegrationTests PRIVATE Qt6::Core Advapi32)
        add_test(NAME DesktopIntegrationTests COMMAND DesktopIntegrationTests)

        add_executable(VoiceInputTests
            tests/VoiceInputTests.cpp
            src/app/VoiceInput.cpp
            src/app/VoiceInput.h
            src/platform/Microphone.cpp
            src/platform/Microphone.h
        )
        target_include_directories(VoiceInputTests PRIVATE src)
        target_link_libraries(VoiceInputTests PRIVATE Qt6::Core Qt6::Network Winmm)
        add_test(NAME VoiceInputTests COMMAND VoiceInputTests)
    endif()
endif()
