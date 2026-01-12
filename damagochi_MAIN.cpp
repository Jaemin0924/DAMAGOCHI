#include <iostream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>

static std::string url_decode(const std::string &s){
    std::string out;
    for(size_t i=0;i<s.size();++i){
        char c=s[i];
        if(c=='+') out.push_back(' ');
        else if(c=='%' && i+2<s.size()){
            char hex[3] = {s[i+1], s[i+2], 0};
            int val = (int)strtol(hex, NULL, 16);
            out.push_back((char)val);
            i += 2;
        } else out.push_back(c);
    }
    return out;
}

static std::string form_value(const std::string &body, const std::string &key){
    std::string needle = key + "=";
    size_t p = body.find(needle);
    if(p==std::string::npos) return std::string();
    p += needle.size();
    size_t e = body.find('&', p);
    std::string raw = (e==std::string::npos) ? body.substr(p) : body.substr(p, e-p);
    return url_decode(raw);
}

static std::string cookie_value(const std::string &cookies, const std::string &name){
    std::string needle = name + "=";
    size_t p = cookies.find(needle);
    if(p==std::string::npos) return std::string();
    p += needle.size();
    size_t e = cookies.find(';', p);
    if(e==std::string::npos) e = cookies.size();
    std::string v = cookies.substr(p, e-p);
    while(!v.empty() && v[0]==' ') v.erase(0,1);
    return v;
}

static int ensure_saves_dir(){
    struct stat st;
    if(stat("./saves", &st) != 0){
        int r = mkdir("./saves", 0777);
        return r==0 ? 1 : 0;
    }
    return S_ISDIR(st.st_mode) ? 1 : 0;
}

static int load_user(const std::string &user, const std::string &pass, int &hunger, int &happiness, int &energy, time_t &ts, int check_pass){
    char path[512];
    std::snprintf(path, sizeof(path), "./saves/%s.txt", user.c_str());
    FILE *f = std::fopen(path, "r");
    if(!f) return 0;
    char stored_pass[256];
    if(std::fscanf(f, "%255s %d %d %d %ld", stored_pass, &hunger, &happiness, &energy, &ts)!=5){
        std::fclose(f);
        return 0;
    }
    std::fclose(f);
    if(check_pass){
        if(std::string(stored_pass) != pass) return -1;
    }
    return 1;
}

static int save_user(const std::string &user, const std::string &pass, int hunger, int happiness, int energy, time_t ts){
    char path[512];
    std::snprintf(path, sizeof(path), "./saves/%s.txt", user.c_str());
    FILE *f = std::fopen(path, "w");
    if(!f) return 0;
    std::fprintf(f, "%s %d %d %d %ld", pass.c_str(), hunger, happiness, energy, (long)ts);
    std::fclose(f);
    return 1;
}

static void send_header_cookie(const std::string &cookie_name, const std::string &cookie_value){
    if(cookie_value.empty()) return;
    std::printf("Set-Cookie: %s=%s; Path=/; HttpOnly\r\n", cookie_name.c_str(), cookie_value.c_str());
}

static void print_html_head(){
    std::printf("Content-Type: text/html; charset=utf-8\r\n\r\n");
    std::printf("<!doctype html><html><head><meta charset=\"utf-8\"><title>Damagochi</title></head><body>");
}

static void print_html_footer(){
    std::printf("</body></html>");
}

int main(){
    ensure_saves_dir();
    const char *method = std::getenv("REQUEST_METHOD");
    const char *cookie_env = std::getenv("HTTP_COOKIE");
    std::string cookies = cookie_env ? cookie_env : std::string();
    std::string current_user = cookie_value(cookies, "dam_user");
    if(!method) method = "GET";
    if(std::strcmp(method, "POST")==0){
        const char *len_s = std::getenv("CONTENT_LENGTH");
        int len = len_s ? std::atoi(len_s) : 0;
        std::string body;
        body.resize(len);
        if(len>0) std::fread(&body[0], 1, len, stdin);
        std::string action = form_value(body, "action");
        if(action=="register"){
            std::string user = form_value(body, "username");
            std::string pass = form_value(body, "password");
            int hunger=50, happiness=50, energy=50; time_t ts = std::time(NULL);
            save_user(user, pass, hunger, happiness, energy, ts);
            std::printf("Set-Cookie: dam_user=%s; Path=/; HttpOnly\r\n", user.c_str());
            print_html_head();
            std::printf("<h2>Registered and logged in as %s</h2>", user.c_str());
            std::printf("<a href=\"\">Go to game</a>");
            print_html_footer();
            return 0;
        } else if(action=="login"){
            std::string user = form_value(body, "username");
            std::string pass = form_value(body, "password");
            int hunger,happiness,energy; time_t ts;
            int r = load_user(user, pass, hunger, happiness, energy, ts, 1);
            if(r==1){
                std::printf("Set-Cookie: dam_user=%s; Path=/; HttpOnly\r\n", user.c_str());
                print_html_head();
                std::printf("<h2>Logged in as %s</h2><a href=\"\">Go to game</a>", user.c_str());
                print_html_footer();
                return 0;
            } else {
                print_html_head();
                std::printf("<h2>Login failed</h2><a href=\"\">Back</a>");
                print_html_footer();
                return 0;
            }
        } else if(action=="logout"){
            std::printf("Set-Cookie: dam_user=; Path=/; HttpOnly; Max-Age=0\r\n");
            print_html_head();
            std::printf("<h2>Logged out</h2><a href=\"\">Back</a>");
            print_html_footer();
            return 0;
        } else if(action=="act"){
            if(current_user.empty()){
                print_html_head();
                std::printf("<h2>Not logged in</h2><a href=\"\">Login</a>");
                print_html_footer();
                return 0;
            }
            std::string which = form_value(body, "which");
            int hunger,happiness,energy; time_t ts;
            int r = load_user(current_user, std::string(), hunger, happiness, energy, ts, 0);
            if(r!=1){
                print_html_head();
                std::printf("<h2>User load failed</h2><a href=\"\">Back</a>");
                print_html_footer();
                return 0;
            }
            time_t now = std::time(NULL);
            int delta = (int)((now - ts) / 30);
            if(delta>0){
                hunger += delta*2;
                happiness -= delta*1;
                energy -= delta*1;
            }
            if(which=="feed") hunger -= 20;
            else if(which=="play") happiness += 20, energy -= 10;
            else if(which=="sleep") energy += 30, hunger += 10;
            if(hunger<0) hunger=0; if(hunger>100) hunger=100;
            if(happiness<0) happiness=0; if(happiness>100) happiness=100;
            if(energy<0) energy=0; if(energy>100) energy=100;
            save_user(current_user, std::string(""), hunger, happiness, energy, now);
            print_html_head();
            std::printf("<h2>Action applied</h2><a href=\"\">Back to game</a>");
            print_html_footer();
            return 0;
        }
    }
    print_html_head();
    if(current_user.empty()){
        std::printf("<h1>Damagochi</h1>");
        std::printf("<h3>Login</h3>");
        std::printf("<form method=\"post\">User: <input name=\"username\"> Pass: <input name=\"password\" type=\"password\"> <input type=\"hidden\" name=\"action\" value=\"login\"> <input type=\"submit\" value=\"Login\"></form>");
        std::printf("<h3>Register</h3>");
        std::printf("<form method=\"post\">User: <input name=\"username\"> Pass: <input name=\"password\" type=\"password\"> <input type=\"hidden\" name=\"action\" value=\"register\"> <input type=\"submit\" value=\"Register\"></form>");
    } else {
        int hunger,happiness,energy; time_t ts;
        int r = load_user(current_user, std::string(), hunger, happiness, energy, ts, 0);
        if(r!=1){
            std::printf("<h2>Failed to load user %s</h2>", current_user.c_str());
            std::printf("<form method=\"post\"><input type=\"hidden\" name=\"action\" value=\"logout\"><input type=\"submit\" value=\"Clear cookie\"></form>");
            print_html_footer();
            return 0;
        }
        time_t now = std::time(NULL);
        int delta = (int)((now - ts) / 30);
        if(delta>0){
            hunger += delta*2;
            happiness -= delta*1;
            energy -= delta*1;
            if(hunger<0) hunger=0; if(hunger>100) hunger=100;
            if(happiness<0) happiness=0; if(happiness>100) happiness=100;
            if(energy<0) energy=0; if(energy>100) energy=100;
            save_user(current_user, std::string(), hunger, happiness, energy, now);
            ts = now;
        }
        std::printf("<h1>Welcome %s</h1>", current_user.c_str());
        std::printf("<p>Hunger: %d /100<br>Happiness: %d /100<br>Energy: %d /100</p>", hunger, happiness, energy);
        std::printf("<form method=\"post\"> <input type=\"hidden\" name=\"action\" value=\"act\"> <button name=\"which\" value=\"feed\">Feed</button> <button name=\"which\" value=\"play\">Play</button> <button name=\"which\" value=\"sleep\">Sleep</button> </form>");
        std::printf("<form method=\"post\"><input type=\"hidden\" name=\"action\" value=\"logout\"><input type=\"submit\" value=\"Logout\"></form>");
    }
    print_html_footer();
    return 0;
}
