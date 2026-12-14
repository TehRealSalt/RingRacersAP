include(GitUtilities)

option(RRAP_BUILD_ARCHIPELAGO_PK3 "Create archipelago.pk3" ON)
option(RRAP_BUILD_APWORLD "Create ringracers.apworld" ON)

#
# Generate the game's archipelago.pk3
# It's just our data folder packed into a zip
#

set(RRAP_ARCHIPELAGO_DATA_SOURCE_PATH "${CMAKE_SOURCE_DIR}/apworld/data")
set(RRAP_ARCHIPELAGO_GFX_SOURCE_PATH "${CMAKE_SOURCE_DIR}/apworld/graphics")

set(RRAP_ARCHIPELAGO_DATA_EXPORT_PATH "${CMAKE_BINARY_DIR}/bin/data")
set(RRAP_ARCHIPELAGO_DATA_EXPORT_FILE "${RRAP_ARCHIPELAGO_DATA_EXPORT_PATH}/archipelago.pk3")

set(RRAP_ARCHIPELAGO_DATA_STAGING_PATH "${CMAKE_BINARY_DIR}/apworld/pk3_staging")

if(RRAP_BUILD_ARCHIPELAGO_PK3)
	find_program(ZIP_EXECUTABLE zip)

	if(NOT ZIP_EXECUTABLE)
		message(FATAL_ERROR
			"zip was not found; archipelago.pk3 could not be created.\n"
			"\n"
			"(Set RRAP_BUILD_ARCHIPELAGO_PK3=OFF to skip this.)"
		)
	endif()

	file(GLOB_RECURSE PK3_SOURCES
		"${RRAP_ARCHIPELAGO_DATA_SOURCE_PATH}/*"
	)

	add_custom_command(
		COMMENT "Staging archipelago.pk3"
		DEPENDS ${PK3_SOURCES}
		WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
		OUTPUT "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/.prepped"

		COMMAND ${CMAKE_COMMAND} -E remove_directory "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/archipelago"
		COMMAND ${CMAKE_COMMAND} -E copy_directory "${RRAP_ARCHIPELAGO_DATA_SOURCE_PATH}" "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/archipelago"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/graphics"
		COMMAND ${CMAKE_COMMAND} -E copy_directory "${RRAP_ARCHIPELAGO_GFX_SOURCE_PATH}" "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/graphics"
		COMMAND ${CMAKE_COMMAND} -E touch "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/.prepped"
	)

	add_custom_command(
		COMMENT "Packaging archipelago.pk3"
		DEPENDS "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}/.prepped"
		WORKING_DIRECTORY "${RRAP_ARCHIPELAGO_DATA_STAGING_PATH}"
		OUTPUT "${RRAP_ARCHIPELAGO_DATA_EXPORT_FILE}"

		COMMAND ${CMAKE_COMMAND} -E make_directory "${RRAP_ARCHIPELAGO_DATA_EXPORT_PATH}"
		COMMAND zip -r "${RRAP_ARCHIPELAGO_DATA_EXPORT_FILE}" archipelago graphics
	)

	add_custom_target(
		rrap_pk3 ALL
		DEPENDS "${RRAP_ARCHIPELAGO_DATA_EXPORT_FILE}"
	)

	list(APPEND RRAP_PK3_INSTALL_DATA_DIR "${RRAP_PK3_INSTALL_DIR}" "data")
	list(JOIN RRAP_PK3_INSTALL_DATA_DIR "/" RRAP_PK3_INSTALL_DATA_DIR)

	install(
		FILES "${RRAP_ARCHIPELAGO_DATA_EXPORT_FILE}"
		DESTINATION "${RRAP_PK3_INSTALL_DATA_DIR}"
	)
endif()

#
# Now generate the entire .apworld
#

set(RRAP_ARCHIPELAGO_SOURCE_PATH "" CACHE PATH "Path to Archipelago source; required for RRAP_BUILD_APWORLD")

# We gotta do some wacky crap for Python, because
# Archipelago specifically wants v3.13.x
set(RRAP_PYTHON_EXECUTABLE "" CACHE FILEPATH "Python interpreter to use when running Archipelago from source. (Must be 3.11.9 to 3.13.x, newer will fail!)")

set(RRAP_APWORLD_GAME_NAME "Dr. Robotnik's Ring Racers")

set(RRAP_APWORLD_STAGED_PATH "${CMAKE_CURRENT_BINARY_DIR}/staging")

set(RRAP_APWORLD_AP_UPDATE "${RRAP_ARCHIPELAGO_SOURCE_PATH}/ModuleUpdate.py")
set(RRAP_APWORLD_AP_LAUNCHER "${RRAP_ARCHIPELAGO_SOURCE_PATH}/Launcher.py")
set(RRAP_APWORLD_AP_INPUT_PATH "${RRAP_ARCHIPELAGO_SOURCE_PATH}/worlds/ringracers")
set(RRAP_APWORLD_AP_OUTPUT_WORLD "${RRAP_ARCHIPELAGO_SOURCE_PATH}/build/apworlds/ringracers.apworld")
set(RRAP_APWORLD_AP_OUTPUT_TEMPLATE "${RRAP_ARCHIPELAGO_SOURCE_PATH}/Players/Templates/${RRAP_APWORLD_GAME_NAME}.yaml")

set(RRAP_APWORLD_ARTIFACT_PATH "${CMAKE_BINARY_DIR}/bin")
set(RRAP_APWORLD_ARTIFACT_WORLD "${RRAP_APWORLD_ARTIFACT_PATH}/ringracers.apworld")
set(RRAP_APWORLD_ARTIFACT_TEMPLATE "${RRAP_APWORLD_ARTIFACT_PATH}/${RRAP_APWORLD_GAME_NAME}.yaml")

if(RRAP_BUILD_APWORLD)
	if(NOT RRAP_ARCHIPELAGO_SOURCE_PATH)
		message(FATAL_ERROR
			"RRAP_ARCHIPELAGO_SOURCE_PATH was unset; ringracers.apworld could not be created.\n"
			"More info: https://github.com/ArchipelagoMW/Archipelago/blob/main/docs/running%20from%20source.md \n"
			"\n"
			"(Set RRAP_BUILD_APWORLD=OFF to skip this.)"
		)
	endif()

	set(RRAP_PYTHON "${RRAP_PYTHON_EXECUTABLE}")

	if(NOT RRAP_PYTHON)
		# try to detect if we have a python venv, for lazy people like me
		list(APPEND VENV_PYTHON_CANDIDATES
			"${RRAP_ARCHIPELAGO_SOURCE_PATH}/.venv/bin/python3"
			"${RRAP_ARCHIPELAGO_SOURCE_PATH}/.venv/bin/python"
			"${RRAP_ARCHIPELAGO_SOURCE_PATH}/venv/bin/python3"
			"${RRAP_ARCHIPELAGO_SOURCE_PATH}/venv/bin/python"
		)

		foreach(VENV_PYTHON_CANDIDATE IN LISTS VENV_PYTHON_CANDIDATES)
			if(EXISTS "${VENV_PYTHON_CANDIDATE}")
				set(RRAP_PYTHON "${VENV_PYTHON_CANDIDATE}")
				message(STATUS "Found a Python venv in the Archipelago source path: ${VENV_PYTHON_CANDIDATE}")
				break()
			endif()
		endforeach()
	endif()

	if(RRAP_PYTHON)
		set(Python3_EXECUTABLE "${RRAP_PYTHON}")
	endif()

	find_package(Python3)
	if(NOT Python3_FOUND)
		message(FATAL_ERROR
			"Could not find Python; ringracers.apworld could not be created.\n"
			"More info: https://github.com/ArchipelagoMW/Archipelago/blob/main/docs/running%20from%20source.md \n"
			"(Set RRAP_BUILD_APWORLD=OFF to skip this.)"
		)
	endif()

	message(STATUS "Using Python v${Python3_VERSION}: ${Python3_EXECUTABLE}")

	if(Python3_VERSION VERSION_LESS "3.11" OR NOT Python3_VERSION VERSION_LESS "3.14")
		message(WARNING
			"Archipelago expects Python v3.11.9 thru v3.13.x. Creating ringracers.apworld may fail!\n"
			"More info: https://github.com/ArchipelagoMW/Archipelago/blob/main/docs/running%20from%20source.md \n"
			"(Set RRAP_BUILD_APWORLD=OFF to skip this.)"
		)
	endif()

	git_latest_tag(RRAP_TAG)

	# archipelago.json does not accept tags yet
	# Read here: https://github.com/ArchipelagoMW/Archipelago/issues/5585
	string(REGEX MATCH "^[0-9]+\\.[0-9]+\\.[0-9]+" RRAP_TAG_STRIPPED "${RRAP_TAG}")

	file(GLOB_RECURSE APWORLD_FILES
		CONFIGURE_DEPENDS
		LIST_DIRECTORIES true
		"${CMAKE_CURRENT_SOURCE_DIR}/*"
	)

	configure_file(
		"${CMAKE_CURRENT_SOURCE_DIR}/version.py.in"
		"${CMAKE_CURRENT_BINARY_DIR}/version.py"
		@ONLY
	)

	configure_file(
		"${CMAKE_CURRENT_SOURCE_DIR}/archipelago.json.in"
		"${CMAKE_CURRENT_BINARY_DIR}/archipelago.json"
		@ONLY
	)

	add_custom_command(
		VERBATIM
		OUTPUT "${RRAP_APWORLD_ARTIFACT_WORLD}" "${RRAP_APWORLD_ARTIFACT_TEMPLATE}"
		WORKING_DIRECTORY "${RRAP_ARCHIPELAGO_SOURCE_PATH}"
		DEPENDS ${APWORLD_FILES}
		COMMENT "Building ringracers.apworld & ${RRAP_APWORLD_GAME_NAME}.yaml"

		# reset staging to source apworld folder
		COMMAND "${CMAKE_COMMAND}" -E rm -rf "${RRAP_APWORLD_STAGED_PATH}"
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${RRAP_APWORLD_STAGED_PATH}"
		COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}" "${RRAP_APWORLD_STAGED_PATH}"

		# copy configure'd files into staging
		COMMAND "${CMAKE_COMMAND}" -E copy ${CMAKE_CURRENT_BINARY_DIR}/version.py "${RRAP_APWORLD_STAGED_PATH}/version.py"
		COMMAND "${CMAKE_COMMAND}" -E copy ${CMAKE_CURRENT_BINARY_DIR}/archipelago.json "${RRAP_APWORLD_STAGED_PATH}/archipelago.json"

		# copy staging to AP source
		COMMAND "${CMAKE_COMMAND}" -E make_directory "${RRAP_APWORLD_AP_INPUT_PATH}"
		COMMAND "${CMAKE_COMMAND}" -E copy_directory "${RRAP_APWORLD_STAGED_PATH}" "${RRAP_APWORLD_AP_INPUT_PATH}"

		# exec AP tasks
		COMMAND "${Python3_EXECUTABLE}" "${RRAP_APWORLD_AP_UPDATE}" --yes
		COMMAND "${Python3_EXECUTABLE}" "${RRAP_APWORLD_AP_LAUNCHER}" "Build APWorlds" -- ${RRAP_APWORLD_GAME_NAME} --skip_open_folder
		COMMAND "${Python3_EXECUTABLE}" "${RRAP_APWORLD_AP_LAUNCHER}" "Generate Template Options" -- --skip_open_folder

		# copy generated stuff back over
		COMMAND "${CMAKE_COMMAND}" -E copy "${RRAP_APWORLD_AP_OUTPUT_WORLD}" "${RRAP_APWORLD_ARTIFACT_WORLD}"
		COMMAND "${CMAKE_COMMAND}" -E copy "${RRAP_APWORLD_AP_OUTPUT_TEMPLATE}" "${RRAP_APWORLD_ARTIFACT_TEMPLATE}"
	)

	add_custom_target(
		rrap_apworld ALL
		DEPENDS "${RRAP_APWORLD_ARTIFACT_WORLD}" "${RRAP_APWORLD_ARTIFACT_TEMPLATE}"
	)
endif()
