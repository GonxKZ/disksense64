# Adds every subfolder of <folder> that has a recipe.
# A new module, test or benchmark only needs its own folder: there is no shared list to edit.
function(disksense_add_subfolders folder)
    file(GLOB recipes CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${folder}/*/CMakeLists.txt)
    foreach(recipe IN LISTS recipes)
        cmake_path(GET recipe PARENT_PATH subfolder)
        add_subdirectory(${subfolder})
    endforeach()
endfunction()
