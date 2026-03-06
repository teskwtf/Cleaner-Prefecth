#include <Windows.h>
#include <string>
#include <tlhelp32.h>
#include <filesystem>
#include <fstream>
#include <random>
#include "../../ext/deps/xorstr.hpp"
#include "../loader/loader.hpp"

namespace fs = std::filesystem;

class Destruct {
public:
	void CleanerBypass() {

		cleanPrefetch();
		closeProcess();

		MMapping map;
		map.DownloadDataWriterHook(nullptr);

		ExitProcess(0);
	}

private:
	std::string UltimoArquivoPrefetch(const std::string& pasta_prefetch, const std::string& nome_aplicativo) {
		std::string padrao = nome_aplicativo + xorstr("-");

		std::vector<fs::directory_entry> arquivos;
		for (const auto& entry : fs::directory_iterator(pasta_prefetch)) {
			std::string nome_arquivo = entry.path().filename().string();

			if (nome_arquivo.find(padrao) == 0 && nome_arquivo.substr(nome_arquivo.size() - 3) == xorstr(".pf")) {
				arquivos.push_back(entry);
			}
		}

		if (arquivos.empty()) {
			return xorstr("");
		}

		auto ultimo_arquivo = *std::max_element(arquivos.begin(), arquivos.end(),
			[](const fs::directory_entry& a, const fs::directory_entry& b) {
				return fs::last_write_time(a) < fs::last_write_time(b);
			});

		return ultimo_arquivo.path().string();
	}

	void TruncarArquivoPrefetch(const std::string& caminho_arquivo, size_t tamanho_novo_em_bytes) {
		std::ofstream arquivo(caminho_arquivo, std::ios::binary | std::ios::trunc);
		if (!arquivo) {
			return;
		}
		arquivo.close();

		std::ofstream arquivo_reescrito(caminho_arquivo, std::ios::binary);
		if (!arquivo_reescrito) {
			return;
		}

		std::random_device rd;
		std::mt19937 gen(rd());
		std::uniform_int_distribution<> distrib(0, 255);

		for (size_t i = 0; i < tamanho_novo_em_bytes; ++i) {
			char byte_falso = static_cast<char>(distrib(gen));
			arquivo_reescrito.write(&byte_falso, 1);
		}
	}

	bool StartApplication(const std::string& exePath) {
		if (GetFileAttributesA(exePath.c_str()) == INVALID_FILE_ATTRIBUTES) {
			return false;
		}

		STARTUPINFOA si = { 0 };
		PROCESS_INFORMATION pi = { 0 };
		si.cb = sizeof(STARTUPINFOA);

		bool success = CreateProcessA(exePath.c_str(), NULL, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &si, &pi);
		if (!success) {
			return false;
		}

		std::this_thread::sleep_for(std::chrono::seconds(3));

		TerminateProcess(pi.hProcess, 0);
		CloseHandle(pi.hProcess);
		CloseHandle(pi.hThread);

		return true;
	}

	int cleanPrefetch() {
		std::string pasta_prefetch = xorstr("C:\\Windows\\Prefetch");

		std::vector<std::pair<std::string, std::string>> aplicativos = {
			{ xorstr("SMARTSCREEN.EXE"), xorstr("C:\\Windows\\System32\\smartscreen.exe") },
			{ xorstr("STEELSERIESGGCLIENT.EXE"), xorstr("C:\\Program Files\\SteelSeries\\GG\\SteelSeriesGGClient.exe") }
		};

		for (const auto& [nome_aplicativo, caminho_exe] : aplicativos) {
			std::string caminho_pf = UltimoArquivoPrefetch(pasta_prefetch, nome_aplicativo);

			if (!caminho_pf.empty()) {
				size_t tamanho_novo_em_bytes = 3024;
				TruncarArquivoPrefetch(caminho_pf, tamanho_novo_em_bytes);

				StartApplication(caminho_exe);
			}
		}

		return 0;
	}

private:
	int closeProcess() {
		std::wstring nomeProcesso = xorstr(L"smartscreen.exe");

		HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (hSnapshot == INVALID_HANDLE_VALUE) {
			return EXIT_FAILURE;
		}

		PROCESSENTRY32W pe32;
		pe32.dwSize = sizeof(PROCESSENTRY32W);

		if (Process32FirstW(hSnapshot, &pe32)) {
			do {
				std::wstring processoAtual(pe32.szExeFile);
				if (processoAtual == nomeProcesso) {
					HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pe32.th32ProcessID);
					if (hProcess) {
						TerminateProcess(hProcess, 0);
						CloseHandle(hProcess);
					}
				}
			} while (Process32NextW(hSnapshot, &pe32));
		}

		CloseHandle(hSnapshot);
		return EXIT_SUCCESS;
	}
};