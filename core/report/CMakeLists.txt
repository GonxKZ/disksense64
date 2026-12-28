add_library(core_report STATIC file_list.cpp json_writer.cpp output_file.cpp text.cpp)
target_link_libraries(core_report PUBLIC core_model)
