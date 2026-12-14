include(ExternalProject)

set(NeighborhoodSearch "CompactNSearch" CACHE STRING "NeighborhoodSearch chosen by the user at CMake configure time")
set_property(CACHE NeighborhoodSearch PROPERTY STRINGS CompactNSearch cuNSearch TreeNSearch)


if ("${NeighborhoodSearch}" STREQUAL "cuNSearch")

	message(STATUS "Use neighborhood search: cuNSearch")
	
	add_definitions( -DUSE_cuNSearch)	

	if(USE_DOUBLE_PRECISION)
		message("Use cuNSearch with single precision to get a better performance.")
	endif()

	enable_language(CUDA)
	find_package(CUDA 9.0 REQUIRED)
	## cuNSearch
	ExternalProject_Add(
	   Ext_NeighborhoodSearch
	   PREFIX "${CMAKE_SOURCE_DIR}/extern/cuNSearch"
	   GIT_REPOSITORY https://github.com/InteractiveComputerGraphics/cuNSearch.git
	   GIT_TAG "aba3da18cb4f45cd05d729465d1725891ffc33da"
	   INSTALL_DIR ${ExternalInstallDir}/NeighborhoodSearch
	   CMAKE_ARGS -DCMAKE_BUILD_TYPE=${EXT_CMAKE_BUILD_TYPE} -DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS} -DCMAKE_CXX_FLAGS_RELEASE=${CMAKE_CXX_FLAGS_RELEASE} -DCMAKE_INSTALL_PREFIX:PATH=${ExternalInstallDir}/NeighborhoodSearch -DCUNSEARCH_USE_DOUBLE_PRECISION:BOOL=${USE_DOUBLE_PRECISION} -DBUILD_DEMO:BOOL=OFF
	   )

	set(NEIGHBORHOOD_ASSEMBLY_NAME cuNSearch)
	set(NEIGBORHOOD_SEARCH_LINK_DEPENDENCIES general ${CUDA_LIBRARIES})
	add_compile_options(-DGPU_NEIGHBORHOOD_SEARCH)

elseif ("${NeighborhoodSearch}" STREQUAL "CompactNSearch")
	
	message(STATUS "Use neighborhood search: CompactNSearch")
	
	add_definitions( -DUSE_CompactNSearch)	

	# The version can be overridden to benchmark another commit of CompactNSearch.
	set(COMPACTNSEARCH_GIT_REPOSITORY "https://github.com/InteractiveComputerGraphics/CompactNSearch.git" CACHE STRING "Git repository of CompactNSearch")
	set(COMPACTNSEARCH_GIT_TAG "4d07da2ed7c3f7fe084c9b7f22273d045d7ead51" CACHE STRING "Git commit of CompactNSearch")

	# The flat hash maps need a version of CompactNSearch with the options USE_ABSL and USE_ANKERL, and
	# Abseil or unordered_dense must be installed (see absl_DIR and unordered_dense_DIR). The map is a member
	# of a class in the headers of CompactNSearch, so SPlisHSPlasH must be compiled with the same definition.
	set(COMPACTNSEARCH_HASH_MAP "std" CACHE STRING "Hash map used by CompactNSearch: std, absl or ankerl")
	set_property(CACHE COMPACTNSEARCH_HASH_MAP PROPERTY STRINGS std absl ankerl)
	message(STATUS "Hash map of CompactNSearch: ${COMPACTNSEARCH_HASH_MAP}")
	if ("${COMPACTNSEARCH_HASH_MAP}" STREQUAL "absl")
		find_package(absl CONFIG REQUIRED)
		add_definitions( -DUSE_ABSL)
		set(COMPACTNSEARCH_HASH_MAP_ARGS -DUSE_ABSL=ON -Dabsl_DIR=${absl_DIR})
		set(NEIGBORHOOD_SEARCH_LINK_DEPENDENCIES general absl::flat_hash_map general absl::hash)
		set(NEIGBORHOOD_SEARCH_DEPENDENCY_INCLUDE_DIR $<TARGET_PROPERTY:absl::flat_hash_map,INTERFACE_INCLUDE_DIRECTORIES>)
	elseif ("${COMPACTNSEARCH_HASH_MAP}" STREQUAL "ankerl")
		find_package(unordered_dense CONFIG REQUIRED)
		add_definitions( -DUSE_ANKERL)
		set(COMPACTNSEARCH_HASH_MAP_ARGS -DUSE_ANKERL=ON -Dunordered_dense_DIR=${unordered_dense_DIR})
		set(NEIGBORHOOD_SEARCH_LINK_DEPENDENCIES general unordered_dense::unordered_dense)
		set(NEIGBORHOOD_SEARCH_DEPENDENCY_INCLUDE_DIR $<TARGET_PROPERTY:unordered_dense::unordered_dense,INTERFACE_INCLUDE_DIRECTORIES>)
	elseif (NOT "${COMPACTNSEARCH_HASH_MAP}" STREQUAL "std")
		message(FATAL_ERROR "Unknown COMPACTNSEARCH_HASH_MAP: ${COMPACTNSEARCH_HASH_MAP}")
	endif()
	if (COMPACTNSEARCH_HASH_MAP_ARGS AND "${COMPACTNSEARCH_GIT_REPOSITORY}" MATCHES "InteractiveComputerGraphics/CompactNSearch")
		message(FATAL_ERROR "The official CompactNSearch only supports COMPACTNSEARCH_HASH_MAP=std. Set COMPACTNSEARCH_GIT_REPOSITORY and COMPACTNSEARCH_GIT_TAG.")
	endif()

	## CompactNSearch
	ExternalProject_Add(
	   Ext_NeighborhoodSearch
	   PREFIX "${CMAKE_BINARY_DIR}/extern/CompactNSearch"
	   GIT_REPOSITORY ${COMPACTNSEARCH_GIT_REPOSITORY}
	   GIT_TAG "${COMPACTNSEARCH_GIT_TAG}"
	   INSTALL_DIR ${ExternalInstallDir}/NeighborhoodSearch
	   CMAKE_ARGS -DCMAKE_BUILD_TYPE=${EXT_CMAKE_BUILD_TYPE} -DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS} -DCMAKE_CXX_FLAGS_RELEASE=${CMAKE_CXX_FLAGS_RELEASE} -DCMAKE_INSTALL_PREFIX:PATH=${ExternalInstallDir}/NeighborhoodSearch -DUSE_DOUBLE_PRECISION:BOOL=${USE_DOUBLE_PRECISION} -DUSE_AVX2=ON -DBUILD_DEMO:BOOL=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.10 -DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH} ${COMPACTNSEARCH_HASH_MAP_ARGS}
	)
	set(NEIGHBORHOOD_ASSEMBLY_NAME CompactNSearch)
	if(WIN32)
		add_definitions( -D_SILENCE_STDEXT_ARR_ITERS_DEPRECATION_WARNING)
	endif() 

elseif ("${NeighborhoodSearch}" STREQUAL "TreeNSearch")
	
	message(STATUS "Use neighborhood search: TreeNSearch")
	
	add_definitions( -DUSE_TreeNSearch)	
	
	## TreeNSearch
	ExternalProject_Add(
	   Ext_NeighborhoodSearch
	   PREFIX "${CMAKE_BINARY_DIR}/extern/TreeNSearch"
	   GIT_REPOSITORY https://github.com/InteractiveComputerGraphics/TreeNSearch.git
	   GIT_TAG "61cf111f65c01f1d71fb5023ac72ce6bb0e8d6f9"
	   INSTALL_DIR ${ExternalInstallDir}/NeighborhoodSearch
	   CMAKE_ARGS -DCMAKE_BUILD_TYPE=${EXT_CMAKE_BUILD_TYPE} -DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS} -DCMAKE_CXX_FLAGS_RELEASE=${CMAKE_CXX_FLAGS_RELEASE} -DCMAKE_INSTALL_PREFIX:PATH=${ExternalInstallDir}/NeighborhoodSearch -DUSE_DOUBLE_PRECISION:BOOL=${USE_DOUBLE_PRECISION} -DBUILD_DEMO:BOOL=OFF -DCMAKE_DEBUG_POSTFIX=_d -DCMAKE_RELWITHDEBINFO_POSTFIX=_rd -DCMAKE_MINSIZEREL_POSTFIX=_ms
	)
	set(NEIGHBORHOOD_ASSEMBLY_NAME TreeNSearch)
	
endif()

ExternalProject_Get_Property(
	Ext_NeighborhoodSearch
	INSTALL_DIR
)
set(NEIGHBORHOOD_SEARCH_LIBRARIES
	optimized ${INSTALL_DIR}/lib/${LIB_PREFIX}${NEIGHBORHOOD_ASSEMBLY_NAME}${LIB_SUFFIX}
	debug ${INSTALL_DIR}/lib/${LIB_PREFIX}${NEIGHBORHOOD_ASSEMBLY_NAME}_d${LIB_SUFFIX}
	${NEIGBORHOOD_SEARCH_LINK_DEPENDENCIES}
)
set(NEIGHBORHOOD_SEARCH_INCLUDE_DIR ${INSTALL_DIR}/include/ ${NEIGBORHOOD_SEARCH_DEPENDENCY_INCLUDE_DIR})

unset(INSTALL_DIR)
