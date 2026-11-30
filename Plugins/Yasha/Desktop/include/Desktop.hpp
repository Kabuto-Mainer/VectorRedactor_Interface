#pragma once

#include "Core/ApplicationCore.hpp"
#include "Interfaces/IDesktop.hpp"
#include "Utils/TWidget.hpp"

#include <memory>
#include <string>
#include <utility>

class Desktop final : public TWidget
{
public:
    explicit Desktop(std::string file_path) : file_path_(std::move(file_path))
    {
    }

    IDesktop::Error add(std::unique_ptr<TObject> object);
    IDesktop::Error remove(TObject::ID object_id);

    bool processEvent(const IInputPump::Event& event) override;
    void render() override;

private:
    std::string file_path_;
};

class CDesktop final : public IDesktop
{
public:
    explicit CDesktop(Desktop& desktop) : desktop_(desktop)
    {
    }

    Error add(std::unique_ptr<TObject> object) override
    {
        return desktop_.add(std::move(object));
    }
    Error remove(TObject::ID object_id) override
    {
        return desktop_.remove(object_id);
    }

private:
    Desktop& desktop_;
};

ApplicationCore::Error initializeDesktop(std::string file_path);
