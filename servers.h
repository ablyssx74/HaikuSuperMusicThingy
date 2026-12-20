// SuperMusicThingy: the station servers of the Stations tab.
//
// SomaFM is built in. The user can add more servers, of three kinds:
//   icecast       an Icecast server: its status page (status-json.xsl) lists the streams
//   playlist      an M3U or PLS playlist: each entry is a station
//   radiobrowser  a search of the Radio Browser directory (a tag such as "news", or "name:jazz")
// They are kept in <settings>/SuperMusicThingy/servers.txt, one in a line: kind TAB name TAB value.
//
// Included by haiku-supermusicthingy.cpp only (the functions are static).
#ifndef SMT_SERVERS_H
#define SMT_SERVERS_H

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <curl/curl.h>
#include <sys/stat.h>

#include "haiku-supermusicthingy.h"   // Channel

#include "nlohmann/json.hpp"

struct StationServer {
	std::string name;
	std::string kind;		// "icecast", "playlist" or "radiobrowser"
	std::string value;		// the address, or the Radio Browser search
	std::vector<Channel> stations;
	std::string status;		// "" (loaded), "Loading...", or why it could not be loaded
	bool loaded;
	bool expanded;

	StationServer() : loaded(false), expanded(false) {}
};

static std::vector<StationServer> gServers;


static size_t ServersWrite(void* data, size_t size, size_t count, void* out)
{
	std::string* s = static_cast<std::string*>(out);
	if (s->size() > 8 * 1024 * 1024)
		return 0;
	s->append(static_cast<char*>(data), size * count);
	return size * count;
}


static bool ServersHttpGet(const std::string& url, std::string& body)
{
	CURL* curl = curl_easy_init();
	if (curl == NULL)
		return false;
	body.clear();
	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, ServersWrite);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "SuperMusicThingy/1.0");
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);
	CURLcode result = curl_easy_perform(curl);
	long code = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
	curl_easy_cleanup(curl);
	return result == CURLE_OK && code >= 200 && code < 300;
}


static std::string ServersTrim(const std::string& s)
{
	size_t a = s.find_first_not_of(" \t\r\n");
	if (a == std::string::npos)
		return "";
	size_t b = s.find_last_not_of(" \t\r\n");
	return s.substr(a, b - a + 1);
}


static std::string ServersUrlEncode(const std::string& s)
{
	static const char* hex = "0123456789ABCDEF";
	std::string out;
	for (size_t i = 0; i < s.size(); i++) {
		unsigned char c = (unsigned char)s[i];
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			out += (char)c;
		else {
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}


static std::string ServersLower(std::string s)
{
	for (size_t i = 0; i < s.size(); i++)
		s[i] = (char)tolower((unsigned char)s[i]);
	return s;
}


static bool ServersIsStreamUrl(const std::string& s)
{
	return s.compare(0, 7, "http://") == 0 || s.compare(0, 8, "https://") == 0;
}


// A station of another server: the id is its address (it is unique, and the favorites keep it).
static Channel ServersMakeStation(const std::string& title, const std::string& url,
	const std::string& desc, const std::string& listeners, const std::string& server)
{
	Channel c;
	c.title = title.size() > 70 ? title.substr(0, 67) + "..." : title;
	c.id = url;
	c.url = url;
	c.desc = desc.size() > 110 ? desc.substr(0, 107) + "..." : desc;
	c.listeners = listeners;
	c.server = server;
	return c;
}


static bool ServersLoadIcecast(const StationServer& srv, std::vector<Channel>& out,
	std::string& error)
{
	std::string url = ServersTrim(srv.value);
	if (url.find("status-json.xsl") == std::string::npos) {
		while (!url.empty() && url[url.size() - 1] == '/')
			url.erase(url.size() - 1);
		url += "/status-json.xsl";
	}
	std::string body;
	if (!ServersHttpGet(url, body)) {
		error = "The server did not answer";
		return false;
	}
	try {
		nlohmann::json data = nlohmann::json::parse(body);
		nlohmann::json& stats = data["icestats"];
		nlohmann::json sources = stats.contains("source") ? stats["source"]
			: nlohmann::json::array();
		if (sources.is_object()) {
			nlohmann::json one = nlohmann::json::array();
			one.push_back(sources);
			sources = one;
		}
		for (size_t i = 0; i < sources.size(); i++) {
			nlohmann::json& s = sources[i];
			std::string listen = s.value("listenurl", "");
			if (listen.empty() || !ServersIsStreamUrl(listen))
				continue;
			std::string title = ServersTrim(s.value("server_name", ""));
			if (title.empty() || title == "Unspecified name") {
				size_t slash = listen.find_last_of('/');
				title = slash == std::string::npos ? listen : listen.substr(slash + 1);
			}
			std::string desc = ServersTrim(s.value("server_description", ""));
			std::string genre = ServersTrim(s.value("genre", ""));
			if (desc.empty() || desc == "Unspecified description")
				desc = genre;
			else if (!genre.empty() && genre != "various")
				desc += " (" + genre + ")";
			std::string listeners = "0";
			if (s.contains("listeners") && s["listeners"].is_number())
				listeners = std::to_string(s["listeners"].get<long>());
			out.push_back(ServersMakeStation(title, listen, desc, listeners, srv.name));
		}
	} catch (...) {
		error = "Not an Icecast status page";
		return false;
	}
	if (out.empty())
		error = "No streams on this server";
	return !out.empty();
}


static bool ServersLoadPlaylist(const StationServer& srv, std::vector<Channel>& out,
	std::string& error)
{
	std::string body;
	if (!ServersHttpGet(ServersTrim(srv.value), body)) {
		error = "The playlist did not load";
		return false;
	}
	std::istringstream in(body);
	std::string line;
	bool pls = false;
	std::vector<std::string> urls;
	std::vector<std::string> titles;
	std::string pendingTitle;
	while (std::getline(in, line)) {
		line = ServersTrim(line);
		if (line.empty())
			continue;
		std::string lower = ServersLower(line);
		if (lower == "[playlist]") {
			pls = true;
			continue;
		}
		if (pls) {
			size_t eq = line.find('=');
			if (eq == std::string::npos)
				continue;
			std::string key = ServersLower(line.substr(0, eq));
			std::string val = ServersTrim(line.substr(eq + 1));
			if (key.compare(0, 4, "file") == 0 && ServersIsStreamUrl(val)) {
				size_t n = (size_t)atoi(key.c_str() + 4);
				if (urls.size() < n)
					urls.resize(n);
				if (titles.size() < n)
					titles.resize(n);
				if (n > 0)
					urls[n - 1] = val;
			} else if (key.compare(0, 5, "title") == 0) {
				size_t n = (size_t)atoi(key.c_str() + 5);
				if (titles.size() < n)
					titles.resize(n);
				if (urls.size() < n)
					urls.resize(n);
				if (n > 0)
					titles[n - 1] = val;
			}
			continue;
		}
		if (line[0] == '#') {
			if (lower.compare(0, 8, "#extinf:") == 0) {
				size_t comma = line.find(',');
				pendingTitle = comma == std::string::npos ? "" : ServersTrim(line.substr(comma + 1));
			}
			continue;
		}
		if (ServersIsStreamUrl(line)) {
			urls.push_back(line);
			titles.push_back(pendingTitle);
			pendingTitle.clear();
		}
	}
	for (size_t i = 0; i < urls.size(); i++) {
		if (urls[i].empty())
			continue;
		std::string title = i < titles.size() ? titles[i] : "";
		if (title.empty()) {
			size_t slash = urls[i].find_last_of('/');
			title = urls.size() == 1 ? srv.name : urls[i].substr(slash + 1);
		}
		out.push_back(ServersMakeStation(title, urls[i], "", "", srv.name));
	}
	if (out.empty())
		error = "No streams in the playlist";
	return !out.empty();
}


// value: a tag ("news"), or "name:jazz" to search the names
static bool ServersLoadRadioBrowser(const StationServer& srv, std::vector<Channel>& out,
	std::string& error)
{
	std::string value = ServersTrim(srv.value);
	std::string query = "tag=";
	if (ServersLower(value).compare(0, 5, "name:") == 0) {
		query = "name=";
		value = ServersTrim(value.substr(5));
	}
	query += ServersUrlEncode(value)
		+ "&limit=100&hidebroken=true&order=clickcount&reverse=true";
	static const char* hosts[] = { "de1", "nl1", "at1" };
	std::string body;
	bool got = false;
	for (size_t h = 0; h < 3 && !got; h++) {
		std::string url = std::string("https://") + hosts[h]
			+ ".api.radio-browser.info/json/stations/search?" + query;
		got = ServersHttpGet(url, body);
	}
	if (!got) {
		error = "Radio Browser did not answer";
		return false;
	}
	try {
		nlohmann::json data = nlohmann::json::parse(body);
		for (size_t i = 0; i < data.size(); i++) {
			nlohmann::json& s = data[i];
			std::string url = s.value("url_resolved", "");
			if (url.empty())
				url = s.value("url", "");
			std::string name = ServersTrim(s.value("name", ""));
			if (name.empty() || !ServersIsStreamUrl(url))
				continue;
			bool duplicate = false;
			for (size_t k = 0; k < out.size() && !duplicate; k++)
				duplicate = out[k].url == url;
			if (duplicate)
				continue;
			std::string desc = ServersTrim(s.value("country", ""));
			std::string tags = ServersTrim(s.value("tags", ""));
			if (tags.size() > 60)
				tags = tags.substr(0, 60);
			if (!tags.empty())
				desc += desc.empty() ? tags : ", " + tags;
			out.push_back(ServersMakeStation(name, url, desc, "", srv.name));
		}
	} catch (...) {
		error = "Radio Browser sent something unexpected";
		return false;
	}
	if (out.empty())
		error = "No stations found";
	return !out.empty();
}


// Loads the stations of a server (blocking: run it in a thread). False: error says why.
static bool ServersLoad(const StationServer& srv, std::vector<Channel>& out, std::string& error)
{
	out.clear();
	if (srv.kind == "icecast")
		return ServersLoadIcecast(srv, out, error);
	if (srv.kind == "playlist")
		return ServersLoadPlaylist(srv, out, error);
	if (srv.kind == "radiobrowser")
		return ServersLoadRadioBrowser(srv, out, error);
	error = "Unknown kind of server";
	return false;
}


static std::string ServersKindLabel(const std::string& kind)
{
	if (kind == "icecast")
		return "Icecast server";
	if (kind == "playlist")
		return "Playlist (M3U or PLS)";
	return "Radio Browser search";
}


static std::string ServersFilePath(const std::string& home)
{
	return home + "/config/settings/SuperMusicThingy/servers.txt";
}


// The file is read once at the start. No file yet: a News search of Radio Browser is the first server.
static void ServersRead(const std::string& home)
{
	gServers.clear();
	std::ifstream in(ServersFilePath(home).c_str());
	if (!in.is_open()) {
		StationServer news;
		news.name = "News";
		news.kind = "radiobrowser";
		news.value = "news";
		gServers.push_back(news);
		return;
	}
	std::string line;
	while (std::getline(in, line)) {
		size_t a = line.find('\t');
		size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
		if (b == std::string::npos)
			continue;
		StationServer s;
		s.kind = line.substr(0, a);
		s.name = line.substr(a + 1, b - a - 1);
		s.value = line.substr(b + 1);
		s.expanded = false;
		if (s.kind != "icecast" && s.kind != "playlist" && s.kind != "radiobrowser")
			continue;
		if (s.name.empty() || s.value.empty())
			continue;
		gServers.push_back(s);
	}
}


static std::string ServersClean(std::string s)
{
	for (size_t i = 0; i < s.size(); i++)
		if (s[i] == '\t' || s[i] == '\n' || s[i] == '\r')
			s[i] = ' ';
	return ServersTrim(s);
}


static void ServersSave(const std::string& home)
{
	std::string dir = home + "/config/settings/SuperMusicThingy";
	mkdir((home + "/config").c_str(), 0755);
	mkdir((home + "/config/settings").c_str(), 0755);
	mkdir(dir.c_str(), 0755);
	std::ofstream out(ServersFilePath(home).c_str(), std::ios::trunc);
	for (size_t i = 0; i < gServers.size(); i++)
		out << gServers[i].kind << '\t' << ServersClean(gServers[i].name) << '\t'
			<< ServersClean(gServers[i].value) << '\n';
}

#endif	// SMT_SERVERS_H
