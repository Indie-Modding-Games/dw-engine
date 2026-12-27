find_package(LibDataChannel CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# The signaling server's room list, as packages/protocol/netplay.yaml describes it for the server too.
set(netplay_schema ${PROJECT_SOURCE_DIR}/packages/protocol/netplay.yaml)
set(netplay_generator ${PROJECT_SOURCE_DIR}/packages/tooling/codegen)
set(room_listing ${CMAKE_CURRENT_BINARY_DIR}/generated/dwe/net/RoomListing.hpp)
add_custom_command(
    OUTPUT ${room_listing}
    COMMAND Python3::Interpreter -B ${netplay_generator}/netplay.py records --schema ${netplay_schema}
        --out ${room_listing}
    DEPENDS ${netplay_schema} ${netplay_generator}/netplay.py ${netplay_generator}/netplay_records.py
        ${netplay_generator}/netplay_schema.py ${netplay_generator}/netplay_cpp.py ${netplay_generator}/schema_yaml.py
    COMMENT "Generating the room list records from netplay.yaml"
    VERBATIM)

dwe_add_module(net
    LAYER base
    SOURCES
        src/ChannelPeerLink.cpp
        src/ContentPrints.cpp
        src/NetLockstep.cpp
        src/lockstep/LockstepChecksums.cpp
        src/lockstep/LockstepInputs.cpp
        src/NetLoopback.cpp
        src/loopback/LoopbackWire.cpp
        src/ReliableChannel.cpp
        src/reliable/ReliableReceiver.cpp
        src/reliable/ReliableSender.cpp
        src/RoomPhase.cpp
        src/RoomSession.cpp
        src/room/RoomNotices.cpp
        src/room/RoomPhases.cpp
        src/RtcPeerLink.cpp
        src/rtc/RtcBusyKeeper.cpp
        src/rtc/RtcConnection.cpp
        src/rtc/RtcHandle.cpp
        src/rtc/RtcLanes.cpp
        src/rtc/RtcLinkFlow.cpp
        src/rtc/RtcLinkStatus.cpp
        src/rtc/RtcMailbox.cpp
        src/rtc/RtcWebSocket.cpp
        src/signal/DirectoryText.cpp
        src/signal/SignalClient.cpp
        src/signal/SignalJson.cpp
        src/signal/SignalRequests.cpp
        src/signal/SignalUrls.cpp
        src/NetTrustedRoots.cpp
        src/NetWire.cpp
        ${room_listing}
    DEPS core
    # WebRTC data channels and the signaling server's WebSocket (MPL-2.0: vendors/vcpkg-ports/
    # libdatachannel builds it with Mbed TLS and lets its C API take the trusted CA certificates).
    PRIVATE_LIBS LibDataChannel::LibDataChannel nlohmann_json::nlohmann_json
    TEST_LIBS LibDataChannel::LibDataChannel nlohmann_json::nlohmann_json)

target_include_directories(dwe_net PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/generated)

# The signaling server's transcripts the client replays (SignalLobbyContractTests.cpp).
if(TARGET dwe_net_tests)
    target_link_libraries(dwe_net_tests PRIVATE dwe_signal_replay)
endif()

# The system's root certificates (src/NetTrustedRoots.cpp).
if(WIN32)
    target_link_libraries(dwe_net PRIVATE crypt32)
    dwe_unity_exclude("windows.h macros must not reach the sources after it" src/NetTrustedRoots.cpp)
endif()
