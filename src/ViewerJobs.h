#pragma once
#include "ViewerPixels.h"
namespace view {
enum class Task { Decode, Compare, Copy, Edit };
struct Request {
    Task task=Task::Decode;
    ULONGLONG token=0;
    wstring first,second;
    Photo a,b;
    int threshold=0;
    DWORD sequence=0;
};
struct Result {
    Task task=Task::Decode;
    ULONGLONG token=0;
    Photo a,b;
    Diff diff;
    int error=0;
};
constexpr UINT VIEW_DONE=WM_APP+128;
// A single latest request replaces pending work. Each UI action invalidates
// the previous result *before* a new computation starts. Posted messages
// never contain pointers into a window that may already have been closed.
class Jobs {
    std::mutex mutex;
    std::condition_variable wake;
    std::thread thread;
    std::atomic_bool cancelled{false};
    HWND owner=nullptr;
    Request pending;
    Result completed;
    ULONGLONG serial=0;
    bool exit=false;
    static Result execute(Request r,HWND owner){
        Result out;out.token=r.token;out.task=r.task;
        try{
            switch(r.task){
            case Task::Decode:
                out.a=load(r.first.c_str(),!r.second.empty());
                if(!r.second.empty()&&!stop->load())out.b=load(r.second.c_str(),true);
                break;
            case Task::Compare:out.diff=difference(*r.a,*r.b,r.threshold,stop);break;
            case Task::Copy:out.error=copyImage(owner,*r.a,r.sequence);break;
            case Task::Edit:edit(*r.a);break;
            }
        }catch(decltype(VIEW_FAILED) e){out.error=e;}
        catch(...){out.error=VIEW_FAILED;}
        return out;
    }
    void run(){
        HRESULT initialized=RoInitialize(RO_INIT_MULTITHREADED);
        stop=&cancelled;
        for(;;){
            Request r;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock,[this]{return exit||pending.token;});
                if(exit)break;
                r=std::move(pending);pending={};cancelled=false;
            }
            Result result;
            if(SUCCEEDED(initialized))result=execute(std::move(r),owner);
            else{result.task=r.task;result.token=r.token;result.error=VIEW_FAILED;}
            {
                std::lock_guard<std::mutex> lock(mutex);
                if(result.token!=serial||exit||cancelled)continue;
                completed=std::move(result);
                if(owner)PostMessageW(owner,VIEW_DONE,0,0);
            }
        }
        stop=nullptr;
        if(SUCCEEDED(initialized))RoUninitialize();
    }
public:
    void open(HWND window){
        owner=window;thread=std::thread([this]{run();});
    }
    ULONGLONG submit(Request request){
        std::lock_guard<std::mutex> lock(mutex);
        cancelled=true;completed={};request.token=++serial;
        pending=std::move(request);wake.notify_one();return serial;
    }
    void cancel(){
        std::lock_guard<std::mutex> lock(mutex);
        cancelled=true;completed={};pending={};++serial;
    }
    bool take(ULONGLONG token,Result& out){
        std::lock_guard<std::mutex> lock(mutex);
        if(!token||completed.token!=token||serial!=token)return false;
        out=std::move(completed);completed={};return true;
    }
    void quit(){
        {
            std::lock_guard<std::mutex> lock(mutex);
            exit=true;cancelled=true;pending={};completed={};wake.notify_one();
        }
        if(thread.joinable())thread.join();
    }
    ~Jobs(){quit();}
};
} // namespace view
