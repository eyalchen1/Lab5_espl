#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <elf.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Helper Functions ---

// Iterate over program headers
int foreach_phdr(void *map_start, void (*func)(Elf32_Phdr *, int), int arg) {
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start;
    // Point to the first Program Header
    Elf32_Phdr *phdr = (Elf32_Phdr *)((char *)map_start + ehdr->e_phoff);
    
    for (int i = 0; i < ehdr->e_phnum; i++) {
        func(&phdr[i], arg);
    }
    return 0;
}

// --- Loader Function ---
void load_phdr(Elf32_Phdr *phdr, int fd) {
    if (phdr->p_type != PT_LOAD) return;

    // Print Header Info (Task 1 requirement)
    printf("Type: LOAD, Offset: 0x%08x, VAddr: 0x%08x, FileSiz: 0x%05x, MemSiz: 0x%05x, Flags: 0x%x\n",
           phdr->p_offset, phdr->p_vaddr, phdr->p_filesz, phdr->p_memsz, phdr->p_flags);

    // 1. Prepare Alignment
    size_t page_size = 0x1000;
    Elf32_Addr vaddr_aligned = phdr->p_vaddr & ~(page_size - 1);
    off_t offset_aligned     = phdr->p_offset & ~(page_size - 1);
    size_t padding           = phdr->p_vaddr & (page_size - 1);
    
    // Calculate size to map FROM FILE (filesz + padding)
    size_t map_file_size = phdr->p_filesz + padding;

    // 2. Determine Protection Flags
    int prot = 0;
    if (phdr->p_flags & PF_R) prot |= PROT_READ;
    if (phdr->p_flags & PF_W) prot |= PROT_WRITE;
    if (phdr->p_flags & PF_X) prot |= PROT_EXEC;

    // 3. Map the File Segment
    // We only map up to p_filesz. Mapping p_memsz from file can cause SIGBUS if file ends.
    void *mapped = mmap((void*)vaddr_aligned, map_file_size, prot,
                        MAP_PRIVATE | MAP_FIXED, fd, offset_aligned);
    
    if (mapped == MAP_FAILED) {
        perror("mmap file failed");
        exit(1);
    }

    // 4. Handle BSS (p_memsz > p_filesz)
    // The BSS section holds uninitialized variables. We must ensure it exists and is zeroed.
    if (phdr->p_memsz > phdr->p_filesz) {
        
        // A. Zero out the padding in the last page of the file mapping
        // Calculate where the file data ends in virtual memory
        char *bss_start = (char *)(phdr->p_vaddr + phdr->p_filesz);
        
        // Calculate the end of the mapped page
        size_t file_end_offset_in_page = ((size_t)bss_start) & (page_size - 1);
        size_t remaining_in_page = (file_end_offset_in_page == 0) ? 0 : (page_size - file_end_offset_in_page);
        
        // Only memset if we have write permissions
        if (prot & PROT_WRITE) {
             // Zero out up to the page boundary or required memsz, whichever comes first
             size_t zero_len = phdr->p_memsz - phdr->p_filesz;
             if (zero_len > remaining_in_page) zero_len = remaining_in_page;
             memset(bss_start, 0, zero_len);
        }

        // B. Map extra pages anonymously if BSS spills over to new pages
        size_t map_total_size = phdr->p_memsz + padding;
        // Round up to next page boundary
        size_t file_map_end_aligned = (vaddr_aligned + map_file_size + page_size - 1) & ~(page_size - 1);
        size_t total_map_end_aligned = (vaddr_aligned + map_total_size + page_size - 1) & ~(page_size - 1);

        if (total_map_end_aligned > file_map_end_aligned) {
            void *bss_map = mmap((void*)file_map_end_aligned, 
                                 total_map_end_aligned - file_map_end_aligned, 
                                 prot, 
                                 MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS, 
                                 -1, 0);
            if (bss_map == MAP_FAILED) {
                perror("mmap bss failed");
                exit(1);
            }
        }
    }
}

// ... (Your existing foreach_phdr and load_phdr functions remain here) ...

// --- ADD THIS DECLARATION ---
// This tells C that the startup function exists in startup.o
extern int startup(int argc, char **argv, void (*start)());

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <elf-file> <args...>\n", argv[0]);
        return 1;
    }

    // 1. Open File
    char *filename = argv[1];
    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        perror("open failed");
        return 1;
    }

    // 2. Get File Size
    struct stat st;
    if (fstat(fd, &st) != 0) {
        perror("fstat failed");
        close(fd);
        return 1;
    }

    // 3. Map the ENTIRE file
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *) mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (ehdr == MAP_FAILED) {
        perror("mmap headers failed");
        close(fd);
        return 1;
    }

    // 4. Load Segments
    printf("Loading Program Headers...\n");
    foreach_phdr(ehdr, load_phdr, fd);
    
    // Save entry point (Keep this fix you made earlier!)
    Elf32_Addr entry_point = ehdr->e_entry;

    // Clean up
    munmap(ehdr, st.st_size);
    close(fd);

    printf("Starting program at 0x%x\n", entry_point);

    // --- CHANGE STARTS HERE ---
    
    // OLD CODE:
    // void (*entry)() = (void (*)()) entry_point;
    // entry();

    // NEW CODE (Task 2d):
    // We pass argc-1 to ignore "./loader"
    // We pass argv+1 to point to the user program name and its arguments
    startup(argc-1, argv+1, (void *)entry_point);

    // --- CHANGE ENDS HERE ---

    return 0;
}