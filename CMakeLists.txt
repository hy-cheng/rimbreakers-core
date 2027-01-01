cmake_minimum_required(VERSION 3.20)
project(RimBreakersCore LANGUAGES CXX)

add_library(court_rules INTERFACE)
target_compile_features(court_rules INTERFACE cxx_std_20)
target_include_directories(court_rules INTERFACE Game/Source/T3Hoops)

add_executable(first_step examples/first_step.cpp)
target_link_libraries(first_step PRIVATE court_rules)

include(CTest)
option(BUILD_SIMULATION "Build the full 3v3 host" ON)
if(BUILD_SIMULATION OR BUILD_TESTING)
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
endif()
if(BUILD_SIMULATION)
    set(manifest "${PROJECT_SOURCE_DIR}/sim/sources.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${manifest}")
    file(READ "${manifest}" sources)
    string(JSON count LENGTH "${sources}")
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        string(JSON unit GET "${sources}" ${i})
        list(APPEND gameplay "Game/Source/T3Hoops/${unit}")
    endforeach()
    add_library(match_engine STATIC ${gameplay})
    target_link_libraries(match_engine PUBLIC court_rules)
    target_include_directories(match_engine PUBLIC sim/ue_shim sim examples "${PROJECT_BINARY_DIR}")
    target_precompile_headers(match_engine PRIVATE <CoreMinimal.h>)
    if(MSVC)
        target_compile_options(match_engine PUBLIC /utf-8 /bigobj /MP4)
        target_link_options(match_engine INTERFACE /STACK:8388608)
    else()
        target_compile_options(match_engine PUBLIC -ffp-contract=off)
    endif()
    set(loader "${PROJECT_BINARY_DIR}/generated_data_loader.inl")
    add_custom_command(OUTPUT "${loader}"
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/sim/gen_data_loader.py" "${loader}"
        DEPENDS sim/gen_data_loader.py Game/Source/T3Hoops/HoopsData.h Game/Source/T3Hoops/HeroStyle.h Game/Source/T3Hoops/HiddenRatings.h VERBATIM)
    add_executable(core_match sim/runner.cpp "${loader}")
    target_link_libraries(core_match PRIVATE match_engine)
    if(BUILD_TESTING)
        add_executable(gameplay_tests tests/gameplay.cpp tests/plugins.cpp tests/seat_gear.cpp "${loader}")
        target_sources(gameplay_tests PRIVATE tests/ground3.cpp tests/turbo_effort.cpp)
        add_test(NAME match.turbo_effort COMMAND gameplay_tests Core.Turbo.Effort Core.Turbo.Commitment Core.Turbo.Threats Core.Turbo.Gather
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        target_sources(gameplay_tests PRIVATE tests/spin_pickup.cpp tests/palm13.cpp)
        add_test(NAME match.palm13 COMMAND gameplay_tests Core.SpinPickup.Presentation
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        target_sources(gameplay_tests PRIVATE tests/spin_miss.cpp)
        target_sources(gameplay_tests PRIVATE tests/spin_integration.cpp)
        add_test(NAME match.spin_integration COMMAND gameplay_tests Core.SpinPickup.Exclusion Core.SpinPickup.HeldCarry Core.SpinPickup.LiveLoss
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        add_test(NAME match.spin_miss COMMAND gameplay_tests Core.SpinPickup.Miss Core.SpinPickup.Crossing
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        target_sources(gameplay_tests PRIVATE tests/post_flight.cpp)
        add_test(NAME match.post_flight COMMAND gameplay_tests Core.PostFlight Core.PostFlightAccess Core.PostFlightBoundary Core.PostFlightIsolation
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        target_sources(gameplay_tests PRIVATE tests/between_scope.cpp)
        target_sources(gameplay_tests PRIVATE tests/split_support.cpp)
        add_dependencies(gameplay_tests core_match)
        target_sources(gameplay_tests PRIVATE tests/fade_inputs.cpp tests/fade_pickup.cpp)
        foreach(suite IN ITEMS BowlThrough TrioIntegration PassPressure SigMoves GuardCushion AIHelpDefense AIHandle AIScreens AIUltimateSpot AITripleThreat
                               DribbleRead SetPlay InboundRoles LatePress AILateClock HeavyLegs RimAttack ShotOpenness DriveRace AIInitiator TrioUltimates PolicySetup)
            target_sources(gameplay_tests PRIVATE Game/Source/T3Hoops/${suite}Tests.cpp)
        endforeach()
        target_include_directories(gameplay_tests PRIVATE tests)
        option(EXTENDED_FIXTURES "Compile additional diagnostic scenarios" OFF)
        if(EXTENDED_FIXTURES)
            file(GLOB scenarios CONFIGURE_DEPENDS Game/Source/T3Hoops/*Tests.cpp)
            target_sources(gameplay_tests PRIVATE ${scenarios})
            target_precompile_headers(gameplay_tests PRIVATE <CoreMinimal.h>)
        endif()
        target_link_libraries(gameplay_tests PRIVATE match_engine)
        add_test(NAME match.gameplay COMMAND gameplay_tests
            T3.Rules.FrameModsHandle Core.BetweenRetreat Core.StrokeContinuity Core.SplitLoss Core.SplitLossLive Core.SplitLossBoundaries Core.SplitOpenFloor Core.StepRecovery Core.RetreatLimits Core.RetreatAlignment
            Core.ScoreMovePair Core.ScoreMoveGuards Core.RunningHook Core.HookCarry Core.ScoreInterruptions Core.BlockMomentum
            Core.OneLegRelease Core.FadePickup Core.FadeInputs Core.FadeReach Core.OrdinaryPlant Core.FadeRhythm Core.FadeLateContest Core.OneLegInterrupt Core.ScoreRecovery Core.EuroCarry Core.EuroBlock Core.SpinLanding Core.ScoringRecovery Core.ScoringRebound Core.UserPutback
            Core.ReachByInch Core.InKeyProtection Core.PostSize Core.PostClock Core.PostDeadlineContest
            Core.CrossShot Core.Downcourt Core.SharedGameplay Core.Plugins.Base Core.Plugins.Scope Core.Plugins.Decisions Core.Plugins.Ultimates
            Core.Plugins.Activation Core.Plugins.ManualDefense Core.Plugins.Equip Core.Plugins.ShotSetup Core.Plugins.SeatGear T3.Policy.Three.UltimateSpot
            T3.Trio.PassPressure.Roll T3.Trio.PassPressure.Touch T3.Trio.PassPressure.Transfer
            T3.Rules.StickDribble T3.Rules.CrossoverClock
            T3.Trio.PassPressure.Errors T3.Trio.PassPressure.Sideline
            T3.Trio.Integration.Regulation T3.Trio.Integration.ReleaseAndSuddenDeath
            T3.Trio.Integration.ScoreAndRestart T3.Trio.Integration.InboundRead T3.Trio.Integration.SwitchStealPass
            T3.Trio.Integration.IronAndRecovery T3.Trio.Integration.BlockTipAndCounter
            T3.Trio.Integration.ContactKeepsPossession T3.Defense.BowlThrough
            T3.Defense.StationaryCushion T3.Defense.DropCoverage
            T3.Policy.Help.Possessions T3.Policy.Help.VisibleRun
            T3.Policy.Help.RotateAndRelease T3.Policy.Help.StayHome T3.Policy.Help.KickRecovery
            T3.Policy.Help.SharedCoverage T3.Policy.Help.BlindAndCalled T3.Policy.Help.ApproachingPick
            T3.Policy.Screens.PressBreak T3.Policy.Screens.PressureOutlet T3.Policy.Screens.SinglePressure
            T3.Policy.Screens.SwingAfterEscape T3.Policy.Screens.PassWindow
            T3.Policy.Screens.HumanCall T3.Policy.Screens.ContactExits
            T3.Policy.Screens.PressureAndCall T3.Policy.Screens.NearHipOnCatch
            T3.Policy.Handle.SpotChoice T3.Policy.Handle.PostEntry
            T3.Policy.Handle.PostSequence T3.Policy.Handle.PostCommitment T3.Policy.Handle.PostHelp
            T3.Policy.Handle.AcceptedDribble T3.Trio.Inbound.OutletChoice T3.Policy.Three.ShotPlans
            T3.Trio.Inbound.BoundaryRoles T3.Policy.LateClock.Branches T3.Policy.LateClock.HornRelease
            T3.Policy.LateClock.Backcourt T3.Policy.LateClock.Pressed T3.Policy.LateClock.FullCourtPress
            T3.Policy.Three.EarlyEntry T3.Policy.Three.SetPassing T3.Policy.Three.QuickSets
            T3.Policy.Three.OpenBackcut T3.Policy.Three.BackcutDelivery
            T3.Rules.HeavyLegs T3.Rules.HeavyLegsPoster
            T3.Rules.RimAttack.AIBreakaway T3.Rules.RimAttack.DunkPreference
            T3.Rules.RimAttack.OpenDunkReach T3.Policy.Three.OpenPaintStep
            T3.Rules.ShotOpenness T3.Rules.ShoulderContest T3.Rules.RimAttack.GatherContact T3.Policy.Three.ClockFade
            T3.Policy.Advantage.ShoulderRun T3.Policy.Advantage.SecondRead T3.Policy.Advantage.DriveReset
            T3.Policy.Advantage.KickRollback T3.Policy.TripleThreat.Exit T3.Policy.TripleThreat.HelpKick
            T3.Policy.Transition.Diagonal T3.Policy.Transition.OutletLane
            T3.Policy.Transition.ShowForRecovery T3.Policy.Three.Initiator
            T3.Policy.Transition.InitiatorOutlet T3.Policy.Transition.BringUp
            T3.Policy.Three.UltimateWindow T3.Policy.Three.ChargeIndependent T3.Policy.SharedStopSetup)
        set_tests_properties(match.gameplay PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        add_test(NAME match.between_scope COMMAND gameplay_tests Core.BetweenScope Core.SplitSupport Core.SplitExposure WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        add_test(NAME match.spin_pickup COMMAND gameplay_tests Core.SpinPickup.Motion Core.SpinPickup.Guards Core.SpinPickup.Interrupt Core.SpinPickup.Races
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        add_test(NAME match.ground3 COMMAND gameplay_tests Core.Ground3.Timing Core.Ground3.Contact
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        add_test(NAME match.seeded COMMAND "${CMAKE_COMMAND}" -E env
            "RIMBREAKERS_SIM_BINARY=$<TARGET_FILE:core_match>"
            "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/simulation.py")
    endif()
endif()

if(BUILD_TESTING)
    add_executable(rule_tests tests/rules.cpp)
    target_link_libraries(rule_tests PRIVATE court_rules)
    foreach(rule IN ITEMS launch aim height layup)
        add_test(NAME rules.${rule} COMMAND rule_tests ${rule})
    endforeach()
    add_test(NAME repository COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/repository.py")
    add_test(NAME data.timing COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/sim/stage_timing.py" --check)
    add_test(NAME data.roster COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tests/roster.py")
endif()
