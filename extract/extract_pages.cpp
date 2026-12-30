#include "extract_pages.hpp"

#include <system_error>

std::optional<std::vector<std::string>> page_extractor(const std::filesystem::path& filepath){
    /* Checks whether the file is a 
    regular file, like a PDF named notes.pdf
    versus a folder called notes.pdf (irregular). If the
    file specified does not exist, is_regular_file()
    returns false.
    pdftotext handles the possibilities of the file being
    a PDF but broken,or encrypted or a non-PDF file.
    Passing ec makes it return false instead of throwing
    when the path can't be checked, for example inside a
    folder we have no permission to open.*/
    std::error_code ec;
    if(!std::filesystem::is_regular_file(filepath, ec)){
        std::cerr << "file does not exist, is irregular, or can't be accessed: " << filepath << '\n';
        return std::nullopt;
    }

    /* fork() to run 
    "pdftotext -q filepath -"
    and use pipe() and dup2() to redirect
    its output to this program.
    */
    int fds[2];
    if(pipe(fds) == -1){
        std::cerr << "could not create a pipe for " << filepath << '\n';
        return std::nullopt;
    };
    pid_t PID = fork();
    if(PID < 0){
        std::cerr << "could not create child process for " << filepath << '\n'; 
        close(fds[0]);
        close(fds[1]);
        return std::nullopt;
    }
    if(PID==0){
        /* Child process: runs "pdftotext -q path/to/file.pdf -".
        -q keeps its syntax warnings off the terminal. A failure
        still shows in the exit status, which the parent checks.
        We need to move the file
        descriptor from its 
        current slot to slot 1.
        */
        dup2(fds[1],1); 
        close(fds[0]);
        close(fds[1]);

        execlp("pdftotext", "pdftotext", "-q", filepath.c_str(), "-", nullptr);
        _exit(127);
    }

    /* Parent process: Close the read-permitted
    file descriptor, and read from the write-permi
    */
    close(fds[1]);
    char buf[4096];
    std::string output;
    ssize_t n;
    while((n = read(fds[0],buf, sizeof(buf))) > 0) {
        output.append(buf,n);
    }
    close(fds[0]);

    int status;
    if(waitpid(PID, &status, 0) == -1){
        std::cerr << "could not wait for pdftotext: " << filepath << '\n';
        return std::nullopt;
    }

    if(n < 0){
        std::cerr << "file read incompletely, or other reading error" << '\n';
        return std::nullopt;
    }

    if(!WIFEXITED(status) || WEXITSTATUS(status) != 0){
        std::cerr << "pdftotext failed on " << filepath << '\n';
        return std::nullopt;
    }
    /*Split pages by \f, 
    assemble list of pages
    and return it. 
    */
    std::size_t start = 0;
    std::vector<std::string> pages;
    for(std::size_t i = 0; i < output.size(); i++){
        char c = output[i];
        if(c == '\f'){
            pages.push_back(output.substr(start, i-start));
            start = i+1;
        }
    }
    if(start < output.size()) pages.push_back(output.substr(start,output.size()-start));
    return pages;
}