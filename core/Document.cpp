#include "Document.h"

Document::Document()
{
}

std::string Document::Text() const
{
    if (text_provider_)
    {
        return text_provider_();
    }
    return initial_content_;
}

void Document::LoadContent(const std::string &text)
{
    initial_content_ = text;
    dirty_ = false;
}

void Document::SetTextProvider(TextProvider provider)
{
    text_provider_ = std::move(provider);
}

void Document::ReleaseInitialContent()
{
    initial_content_.clear();
    initial_content_.shrink_to_fit();
}

void Document::SetPath(const std::filesystem::path &path)
{
    doc_path_ = path;
}

std::filesystem::path Document::GetPath() const
{
    return doc_path_;
}

void Document::MarkClean()
{
    dirty_ = false;
}

void Document::MarkDirty()
{
    dirty_ = true;
}
