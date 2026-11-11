//
// Created by davidson on 11/9/26.
//

#ifndef LOW_LATENCY_MULTIPLEXOR_H
#define LOW_LATENCY_MULTIPLEXOR_H
#include <deque>
#include <functional>
#include <vector>

class Event {

};

class EventListener {
public:
    virtual ~EventListener() = default;
    virtual void onEvent(Event& e) = 0;
    virtual void sendEvent(Event& e) = 0;
};

class Multiplexor {
public:
    void run_loop() {
        while (1) {
            check_events();
            dispatch_events();
        }
    }

    void registerCallback(const std::function<void()>& callback) {
        callbacks.push_back(callback);
    }

    // check sockets, file I/O do I have a message to read?
    void check_events() {
        for (auto& callback : callbacks) {
            callback();
        }
    }

    // do I have a message to send
    void dispatch_events() {
        while (pending.size() > 0) {
            auto event = pending.front();
            pending.pop_front();
            send(event);
        }
    }

    void send(Event event) {
        for (auto& listener : listeners) {
            listener->sendEvent(event);
        }
    }

    void registerEventListener(EventListener* listener) {
        listeners.push_back(listener);
    }

private:
    std::deque<Event> pending;
    std::deque<EventListener*> listeners;
    std::deque<std::function<void()>> callbacks;
};


#endif //LOW_LATENCY_MULTIPLEXOR_H
