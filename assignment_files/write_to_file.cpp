#include <iostream>
#include <filesystem>
#include <fstream>
using namespace std;

void write_to_file()
{
	string cachefilename = "test.txt"; // the name of the file to truncate
	filesystem::path p{ cachefilename }; // the path to the file
	if (filesystem::exists(p)) { // check if the path exists
		{
			//first truncate the file
			fstream(cachefilename, ios::out | ios::trunc); // create and open a fstream object
			// Now write again to the cached file using buf

			// The stat buffer that stores the file attributes from the server
			struct stat st;
			// Call watdfs_cli_getattr to get the file attributes from the server
			int result = watdfs_cli_getattr(p.c_str(), &st);
			// Check if watdfs_cli_getattr succeeded
			if (result == 0) {
				// Create a time point from the modification time of the file on the server
				chrono::system_clock::time_point tp = chrono::system_clock::from_time_t(st.st_mtime);
				// Set the last write time of the locally cached file to the time point
				filesystem::last_write_time(p, tp);
			}
			else {
				// Handle watdfs_cli_getattr error
				// …
			}
		}
	else
	{
		//Create cache file
		fstream cache(cachefilename.c_str(), ios::in | ios::out | ios::binary); // open the cache file for both reading and writing in binary mode
		// Write the buffer to the cache file
		//cache.seekp(offset); // move the write position to the offset
		cache.write(buf, size); // write the buffer to the cache file
		// Flush the cache file to disk
		cache.flush();
		// close the cache file
		cache.close();
	}
	}
}
