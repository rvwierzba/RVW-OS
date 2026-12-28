/*
 * PROJECT:     RVW OS account
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Sign in with Google in the browser of the user (OAuth 2.0 for desktop programs, with PKCE)
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "account.h"
#include "client.h"

/* Only the name, the address and the picture are asked for. The program keeps no key to the account: the answer is read
 * once and the tokens are dropped. */

static const CHAR Page[] =
    "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n\r\n"
    "<!doctype html><meta charset=utf-8><title>RVW OS</title><style>body{margin:0;height:100vh;display:grid;place-items:center;"
    "background:#0d0e14;color:#e8edf7;font:18px system-ui}main{text-align:center}b{display:block;font-size:34px;"
    "margin-bottom:12px;background:linear-gradient(90deg,#2f6bff,#2fbf8f);-webkit-background-clip:text;"
    "background-clip:text;color:transparent}</style><main><b>RVW OS</b>";

static std::string
Narrow(const std::wstring &Text)
{
    INT Length = WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), (INT)Text.size(), NULL, 0, NULL, NULL);
    std::string Result(Length, '\0');

    if (Length)
        WideCharToMultiByte(CP_UTF8, 0, Text.c_str(), (INT)Text.size(), &Result[0], Length, NULL, NULL);
    return Result;
}

static std::wstring
Wide(const std::string &Text)
{
    INT Length = MultiByteToWideChar(CP_UTF8, 0, Text.c_str(), (INT)Text.size(), NULL, 0);
    std::wstring Result(Length, L'\0');

    if (Length)
        MultiByteToWideChar(CP_UTF8, 0, Text.c_str(), (INT)Text.size(), &Result[0], Length);
    return Result;
}

static const CHAR Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static std::string
Encode64(const BYTE *Data, SIZE_T Size)
{
    std::string Result;

    for (SIZE_T i = 0; i < Size; i += 3)
    {
        const ULONG Bits = (Data[i] << 16) | (i + 1 < Size ? Data[i + 1] << 8 : 0) | (i + 2 < Size ? Data[i + 2] : 0);

        Result += Alphabet[Bits >> 18];
        Result += Alphabet[(Bits >> 12) & 63];
        if (i + 1 < Size)
            Result += Alphabet[(Bits >> 6) & 63];
        if (i + 2 < Size)
            Result += Alphabet[Bits & 63];
    }
    return Result;
}

static std::string
Decode64(const std::string &Text)
{
    std::string Result;
    ULONG Bits = 0, Count = 0;

    for (CHAR Character : Text)
    {
        const CHAR *Place = strchr(Alphabet, Character);

        if (!Character || !Place)
            break;
        Bits = (Bits << 6) | (ULONG)(Place - Alphabet);
        Count += 6;
        if (Count >= 8)
        {
            Count -= 8;
            Result += (CHAR)((Bits >> Count) & 0xFF);
        }
    }
    return Result;
}

static std::string
Escape(const std::string &Text)
{
    static const CHAR Hex[] = "0123456789ABCDEF";
    std::string Result;

    for (UCHAR Character : Text)
    {
        if (isalnum(Character) || strchr("-._~", Character))
        {
            Result += (CHAR)Character;
            continue;
        }
        Result += '%';
        Result += Hex[Character >> 4];
        Result += Hex[Character & 15];
    }
    return Result;
}

static std::string
Unescape(const std::string &Text)
{
    std::string Result;

    for (SIZE_T i = 0; i < Text.size(); i++)
    {
        if (Text[i] == '%' && i + 2 < Text.size())
        {
            Result += (CHAR)strtoul(Text.substr(i + 1, 2).c_str(), NULL, 16);
            i += 2;
        }
        else
        {
            Result += Text[i] == '+' ? ' ' : Text[i];
        }
    }
    return Result;
}

/* The text value of a member of a flat JSON object */
static std::string
Member(const std::string &Json, const std::string &Name)
{
    SIZE_T Place = Json.find("\"" + Name + "\"");
    std::string Result;

    if (Place == std::string::npos || (Place = Json.find(':', Place)) == std::string::npos ||
        (Place = Json.find('"', Place)) == std::string::npos)
        return Result;
    for (Place++; Place < Json.size() && Json[Place] != '"'; Place++)
    {
        if (Json[Place] != '\\' || Place + 1 >= Json.size())
        {
            Result += Json[Place];
            continue;
        }
        Place++;
        if (Json[Place] == 'u' && Place + 4 < Json.size())
        {
            std::wstring Units(1, (WCHAR)strtoul(Json.substr(Place + 1, 4).c_str(), NULL, 16));

            Place += 4;
            /* A character outside the basic plane comes as two units */
            if (Units[0] >= 0xD800 && Units[0] < 0xDC00 && Json.compare(Place + 1, 2, "\\u") == 0)
            {
                Units += (WCHAR)strtoul(Json.substr(Place + 3, 4).c_str(), NULL, 16);
                Place += 6;
            }
            Result += Narrow(Units);
        }
        else
        {
            Result += Json[Place] == 'n' ? '\n' : Json[Place] == 't' ? '\t' : Json[Place];
        }
    }
    return Result;
}

static std::string
Parameter(const std::string &Query, const std::string &Name)
{
    SIZE_T Start = 0;

    while (Start < Query.size())
    {
        SIZE_T End = Query.find('&', Start);

        if (End == std::string::npos)
            End = Query.size();
        if (Query.compare(Start, Name.size() + 1, Name + "=") == 0)
            return Unescape(Query.substr(Start + Name.size() + 1, End - Start - Name.size() - 1));
        Start = End + 1;
    }
    return std::string();
}

bool
Fetch(const std::string &Url, const std::string &Post, std::string &Answer)
{
    HINTERNET Session = InternetOpenW(L"RVW OS", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0), Connection = NULL, Request = NULL;
    const std::wstring Address = Wide(Url);
    WCHAR Host[256], Path[2048];
    URL_COMPONENTSW Parts = { sizeof(Parts) };
    DWORD Status = 0, Size = sizeof(Status), Read;
    CHAR Block[8192];

    Answer.clear();
    Parts.lpszHostName = Host;
    Parts.dwHostNameLength = ARRAYSIZE(Host);
    Parts.lpszUrlPath = Path;
    Parts.dwUrlPathLength = ARRAYSIZE(Path);
    if (Session && InternetCrackUrlW(Address.c_str(), 0, 0, &Parts))
        Connection = InternetConnectW(Session, Host, Parts.nPort, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0);
    if (Connection)
        Request = HttpOpenRequestW(Connection, Post.empty() ? L"GET" : L"POST", Path, NULL, NULL, NULL,
                                   INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_COOKIES |
                                   (Parts.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_FLAG_SECURE : 0), 0);
    if (Request &&
        HttpSendRequestW(Request, Post.empty() ? NULL : L"Content-Type: application/x-www-form-urlencoded\r\n", (DWORD)-1,
                         Post.empty() ? NULL : (PVOID)Post.data(), (DWORD)Post.size()) &&
        HttpQueryInfoW(Request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &Status, &Size, NULL))
    {
        while (InternetReadFile(Request, Block, sizeof(Block), &Read) && Read && Answer.size() < 8 << 20)
            Answer.append(Block, Read);
    }
    if (Request)
        InternetCloseHandle(Request);
    if (Connection)
        InternetCloseHandle(Connection);
    if (Session)
        InternetCloseHandle(Session);
    return Status == 200;
}

static std::string
RandomText()
{
    BYTE Bytes[32];

    if (BCryptGenRandom(NULL, Bytes, sizeof(Bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG))
        return std::string();
    return Encode64(Bytes, sizeof(Bytes));
}

/* Waits for the browser to come back to 127.0.0.1 with the answer; other requests, such as the icon, get an empty one */
static std::string
WaitForAnswer(SOCKET Listener, HANDLE Cancel, const std::string &State)
{
    std::string Code;

    while (WaitForSingleObject(Cancel, 0) == WAIT_TIMEOUT)
    {
        TIMEVAL Moment = { 0, 200000 };
        fd_set Set;
        CHAR Buffer[8192];
        std::string Line, Text = Page;
        SOCKET Client;
        INT Length;

        FD_ZERO(&Set);
        FD_SET(Listener, &Set);
        if (select(0, &Set, NULL, NULL, &Moment) <= 0)
            continue;
        Client = accept(Listener, NULL, NULL);
        if (Client == INVALID_SOCKET)
            continue;
        const DWORD Limit = 3000;
        setsockopt(Client, SOL_SOCKET, SO_RCVTIMEO, (const CHAR *)&Limit, sizeof(Limit));
        while (Line.find("\r\n") == std::string::npos && Line.size() < sizeof(Buffer) &&
               (Length = recv(Client, Buffer, sizeof(Buffer), 0)) > 0)
            Line.append(Buffer, Length);

        /* GET /?state=...&code=... HTTP/1.1 */
        const SIZE_T Start = Line.find("/?"), End = Line.find(" HTTP/");
        bool Ours = false;
        if (!Line.compare(0, 4, "GET ") && Start == 4 && End != std::string::npos)
        {
            const std::string Query = Line.substr(Start + 2, End - Start - 2);

            Ours = !State.empty() && Parameter(Query, "state") == State;
            if (Ours)
                Code = Parameter(Query, "code");
        }
        WCHAR Words[256] = L"";
        if (Ours)
            LoadStringW(GetModuleHandleW(NULL), Code.empty() ? IDS_PAGE_DENIED : IDS_PAGE_DONE, Words, ARRAYSIZE(Words));
        Text += Narrow(Words) + "</main>";
        send(Client, Text.c_str(), (INT)Text.size(), 0);
        shutdown(Client, SD_SEND);
        while (recv(Client, Buffer, sizeof(Buffer), 0) > 0)
            ;
        closesocket(Client);
        if (Ours)
            break;
    }
    return Code;
}

bool
SignIn(HANDLE Cancel, PROFILE &Profile)
{
    const std::string Verifier = RandomText(), State = RandomText();
    struct sockaddr_in Address = {};
    INT Size = sizeof(Address);
    BYTE Digest[32];
    std::string Code, Answer;
    WSADATA Data;
    SOCKET Listener;

    if (Verifier.empty() || State.empty() ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, (PUCHAR)Verifier.data(), (ULONG)Verifier.size(), Digest, sizeof(Digest)) ||
        WSAStartup(MAKEWORD(2, 2), &Data))
        return false;
    Address.sin_family = AF_INET;
    Address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    Listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (Listener == INVALID_SOCKET || bind(Listener, (struct sockaddr *)&Address, sizeof(Address)) || listen(Listener, 4) ||
        getsockname(Listener, (struct sockaddr *)&Address, &Size))
    {
        if (Listener != INVALID_SOCKET)
            closesocket(Listener);
        WSACleanup();
        return false;
    }

    const std::string Back = "http://127.0.0.1:" + std::to_string(ntohs(Address.sin_port));
    const std::string Url = std::string(GOOGLE_AUTH_URL "?response_type=code&scope=openid%20email%20profile"
                                        "&code_challenge_method=S256&prompt=select_account&client_id=" GOOGLE_CLIENT_ID) +
                            "&redirect_uri=" + Escape(Back) + "&state=" + State + "&code_challenge=" +
                            Encode64(Digest, sizeof(Digest));
    if ((INT_PTR)ShellExecuteW(NULL, L"open", Wide(Url).c_str(), NULL, NULL, SW_SHOWNORMAL) > 32)
        Code = WaitForAnswer(Listener, Cancel, State);
    closesocket(Listener);
    WSACleanup();
    if (Code.empty() ||
        !Fetch(GOOGLE_TOKEN_URL, "grant_type=authorization_code&client_id=" GOOGLE_CLIENT_ID "&client_secret="
               GOOGLE_CLIENT_SECRET "&code=" + Escape(Code) + "&redirect_uri=" + Escape(Back) + "&code_verifier=" + Verifier,
               Answer))
        return false;

    /* The token comes straight from Google over HTTPS, so its middle part can be read without checking the signature */
    const std::string Token = Member(Answer, "id_token");
    const SIZE_T First = Token.find('.'), Second = First == std::string::npos ? First : Token.find('.', First + 1);
    SecureZeroMemory(&Answer[0], Answer.size());
    if (Second == std::string::npos)
        return false;
    const std::string Claims = Decode64(Token.substr(First + 1, Second - First - 1));
    if (Member(Claims, "aud") != GOOGLE_CLIENT_ID)
        return false;
    Profile.Id = Wide(Member(Claims, "sub"));
    Profile.Name = Wide(Member(Claims, "name"));
    Profile.Email = Wide(Member(Claims, "email"));
    Profile.Picture = Member(Claims, "picture");
    return !Profile.Id.empty();
}
