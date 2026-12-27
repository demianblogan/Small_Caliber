# Downloads a file and makes sure with its hash that it is the right one. A file that is there already is not downloaded again.
# A server sometimes refuses for a moment, so the download is tried several times with longer and longer pauses.
function(small_caliber_download_file URL FILE_PATH HASH)
    if(EXISTS ${FILE_PATH})
        file(SHA256 ${FILE_PATH} FOUND_HASH)
        if(FOUND_HASH STREQUAL HASH)
            return()
        endif()
    endif()

    foreach(PAUSE_IN_SECONDS IN ITEMS 5 15 30 60 0)
        file(DOWNLOAD ${URL} ${FILE_PATH}
            TLS_VERIFY ON
            INACTIVITY_TIMEOUT 60
            STATUS DOWNLOAD_STATUS
            LOG DOWNLOAD_LOG
        )
        list(GET DOWNLOAD_STATUS 0 ERROR_CODE)

        if(ERROR_CODE EQUAL 0)
            file(SHA256 ${FILE_PATH} FOUND_HASH)
            if(FOUND_HASH STREQUAL HASH)
                return()
            endif()
            set(REASON "the hash is ${FOUND_HASH} instead of ${HASH}")
        else()
            list(GET DOWNLOAD_STATUS 1 REASON)
            # CMake does not name the answer of the server, for example 429 for too many requests.
            if(DOWNLOAD_LOG MATCHES "HTTP/[0-9.]+ ([45][0-9][0-9])")
                string(APPEND REASON ", HTTP ${CMAKE_MATCH_1}")
            endif()
        endif()

        # A broken file must not stay in the build folder.
        file(REMOVE ${FILE_PATH})

        if(PAUSE_IN_SECONDS GREATER 0)
            message(STATUS "Could not download ${URL}: ${REASON}. Trying again in ${PAUSE_IN_SECONDS} s")
            execute_process(COMMAND ${CMAKE_COMMAND} -E sleep ${PAUSE_IN_SECONDS})
        endif()
    endforeach()

    message(FATAL_ERROR "Could not download ${URL}: ${REASON}")
endfunction()
