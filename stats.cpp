/*
Program   : stats.cpp
System    : statistics
Function  : Statistics application.
            Usage
            $./stats [<filename>]
            
            Optionally supply name of CSV file to load on command line.
            Load data from a CSV file.
            Enter data.
            Calculate statistics: Standard Deviation and Mean.
            Save original observations as a raw-data CSV file (option 3).
            Load raw-data CSV files (option 4) or supply a filename on startup.
            Print observations and calculated statistics as a text report (option 6).

            Raw-data CSV file (input/output; Oracle APPSDEMO interchange)
            ===========================================================
            Header record:
            PROJECT,[description text]

            Data records:
            [label text],[numeric value]
            One PROJECT header and at least one observation per file.
            PROJECT is a reserved label prefix (case-insensitive; Oracle import).
            Numbers must be finite, with a decimal point and no thousands
            separators. SAVE Data writes sufficient digits to round-trip a double.
            Commas and quotes in text fields use CSV quoting in C++; embedded
            line breaks are not supported. Oracle raw-data export does not escape
            all text fields. For exchange use simple labels/descriptions without
            commas, quotes, line breaks or significant surrounding whitespace.
            Use compatible Oracle field lengths, numeric ranges and import locale.
            Oracle NUMBER and C++ double have different numeric precision.

            e.g.
            PROJECT,This is the project description
            Tom,23.45
            Dick,36.09
            Harry,42.01

            Oracle APPSDEMO data exchange
            ============================
            Oracle to C++: EXPORT.PROJECT_STATS_DATA writes original observations
            to stats_data_[ProjectID]_YYYYMMDD_HH24MISS.csv in DATA_HOME/data_out.
            Load that raw-data file using option 4 or the command line.
            C++ to Oracle: SAVE Data (option 3), copy the raw-data CSV to
            DATA_HOME/received with a new filename and run APP_HOME/com/import_stats.bat.
            Oracle creates a new project. Oracle can import multiple projects per
            file, but this C++ application supports one project per file.

            Reports (output only; NOT valid raw-data input files)
            ===================================================
            Oracle EXPORT.PROJECT_STATS and EXPORT.STATS_EXPORT create statistics
            report CSV files (stats_[ProjectID or name]_YYYYMMDD_HH24MISS.csv).
            They contain a frequency table and calculated statistics for Excel,
            not the labelled original observations for data interchange.
            C++ Print Results (option 6) writes a formatted text report (.txt),
            not a CSV report. It contains observations, count, mean and sample
            standard deviation, displayed at the default stream precision.
            Only SAVE Data and EXPORT.PROJECT_STATS_DATA produce interchange files.

            See README.md for the interface and integration acceptance test.

            TO DO:
            Windows GUI version.
            Android Mobile version.
                 
Author    : Ian Bond
Date      : 20 May 2026

MODIFICATION HISTORY
Version   Log/Ref   Date        Author        Description
==========================================================================================================
1.00      <ref#>    31/05/2026  IAB           Make this compatible with Oracle appsdemo statistics.
                                              Pass the Project Description with the Stats Data to all functions.
                                              Display project desc on all screens.
                                              Enter data: Prompt for Project Desc, supply a default value.
                                              Load data: handle header - store project desc in passed variable. If no header set default value.
                                              Save data: Header row is created from project desc.
                                              Print Results: Save calculated stats as text file.
                                              load Data: Move file operation into a separate function.
                                              Provide a command line option: if csv file specified auto load data.
1.01                03/06/2026  IAB           Create function to display menu header and centre title text.
1.02                04/06/2026  IAB           Improve appearance of box.
1.03                29/11/2026  IAB           Validate single-project CSV before replacing data;
                                             handle quoted fields, preserve double precision,
                                             reject invalid numbers and handle single observations.
1.04                29/11/2026  IAB           Clarify raw-data interchange and report formats.
                                             Documentation only; no executable code changes.
*/

#include <iostream>
#include <fstream>
#include <limits>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>   // EXIT_SUCCESS / EXIT_FAILURE
#include <cmath>
#include <stdexcept>
#include <iomanip>
#include <locale>
#include <utility>
#include <cctype>
#ifdef _WIN32
#include <windows.h>
#endif

// Struct holding a description and the numeric data vector
struct ProjectData {
  std::string description;
  std::vector<std::string> stats_label;
  std::vector<double> stats_data;
};

const std::string g_screen_title = "S T A T I S T I C S";       // Change this to you company or system name

// Open file
std::ifstream file_open(std::string &filename) {
  std::ifstream file(filename);
  return file;
}

// Trim whitespace from an unquoted field or a terminal response.
std::string trim(const std::string& text) {
  const auto start = text.find_first_not_of(" \t\r\n");
  if (start == std::string::npos) return "";
  return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
}

// Oracle identifies PROJECT headers by their first seven characters.
bool project_prefix(const std::string& text) {
  if (text.size() < 7) return false;
  std::string prefix = text.substr(0, 7);
  for (char& c : prefix) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return prefix == "PROJECT";
}

// Parse one CSV record. Support quoted fields and doubled quotes, not multiline fields.
bool parse_csv_record(const std::string& line, std::vector<std::string>& fields) {
  fields.clear();
  size_t i = 0;
  while (true) {
    std::string field;
    // Permit whitespace outside quotes, as with unquoted input.
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i < line.size() && line[i] == '"') {
      ++i;
      bool closed = false;
      while (i < line.size()) {
        char c = line[i++];
        if (c == '"') {
          if (i < line.size() && line[i] == '"') { field += '"'; ++i; }
          else { closed = true; break; }
        } else if (c == '\r' || c == '\n') return false;
        else field += c;
      }
      if (!closed) return false;
      while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
      if (i < line.size() && line[i] != ',') return false;
    } else {
      while (i < line.size() && line[i] != ',') {
        if (line[i] == '"' || line[i] == '\r' || line[i] == '\n') return false;
        field += line[i++];
      }
      field = trim(field);
    }
    fields.push_back(field);
    if (i == line.size()) return true;
    ++i; // delimiter; a trailing comma creates an empty field
  }
}

// Require a complete finite decimal number, independent of the system locale.
bool parse_number(const std::string& text, double& value) {
  const std::string field = trim(text);
  std::istringstream input(field);
  input.imbue(std::locale::classic());
  double result;
  if (!(input >> std::noskipws >> result) || !input.eof() || !std::isfinite(result)) return false;
  // Reject nonzero values that underflow to zero during conversion.
  if (result == 0.0 && field.substr(0, field.find_first_of("eE")).find_first_of("123456789") != std::string::npos)
    return false;
  value = result;
  return true;
}

// Escape text only where required, retaining the simple Oracle CSV layout.
std::string csv_field(const std::string& text) {
  if (text.find_first_of(",\"") == std::string::npos && text == trim(text)) return text;
  std::string field = "\"";
  for (char c : text) {
    if (c == '"') field += '"';
    field += c;
  }
  return field + '"';
}

// Load a single-project raw-data CSV (not a statistics report).
// Do not replace existing data until validation succeeds.
bool load_data(std::string &filename, ProjectData& pd) {
  std::ifstream file = file_open(filename);
  if (!file) {
    std::cerr << "Error: could not open file '" << filename << "'\n";
    return false;
  }
  ProjectData loaded;
  std::string line;
  size_t line_no = 0;
  bool header_seen = false;
  auto invalid = [&](const std::string& message) {
    std::cerr << "Error in '" << filename << "', line " << line_no << ": " << message << '\n';
    return false;
  };
  while (std::getline(file, line)) {
    ++line_no;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line_no == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
    if (trim(line).empty()) continue;
    std::vector<std::string> fields;
    if (!parse_csv_record(line, fields) || fields.size() != 2)
      return invalid("Expected exactly two valid CSV fields.");
    if (project_prefix(fields[0])) {
      if (fields[0].size() != 7) return invalid("PROJECT is a reserved label prefix.");
      if (header_seen) return invalid("Only one PROJECT header is supported.");
      if (trim(fields[1]).empty()) return invalid("Project description is required.");
      loaded.description = fields[1];
      header_seen = true;
    } else {
      if (!header_seen) return invalid("Expected PROJECT header before data.");
      double value;
      if (!parse_number(fields[1], value)) return invalid("Invalid numeric value.");
      loaded.stats_label.push_back(fields[0]);
      loaded.stats_data.push_back(value);
    }
  }
  if (file.bad() || !file.eof()) return invalid("I/O error while reading.");
  if (!header_seen || loaded.stats_data.empty()) return invalid("A project and at least one observation are required.");
  pd = std::move(loaded);
  return true;
}

// Save original observations in raw-data CSV format for C++/Oracle interchange.
// Preserve the precision of a double; do not include calculated statistics.
bool save_data(const std::string& filename, const ProjectData& pd) {
  if (trim(pd.description).empty() || pd.description.find_first_of("\r\n") != std::string::npos ||
      pd.stats_data.empty() || pd.stats_label.size() != pd.stats_data.size()) {
    std::cerr << "Error: invalid project data.\n";
    return false;
  }
  for (size_t i = 0; i < pd.stats_data.size(); ++i) {
    if (!std::isfinite(pd.stats_data[i]) || project_prefix(trim(pd.stats_label[i])) ||
        pd.stats_label[i].find_first_of("\r\n") != std::string::npos) {
      std::cerr << "Error: invalid observation " << i+1 << ".\n";
      return false;
    }
  }
  std::ofstream outfile(filename);
  if (!outfile) {
    std::cerr << "Could not open file: " << filename << '\n';
    return false;
  }
  outfile.imbue(std::locale::classic());
  outfile << std::setprecision(std::numeric_limits<double>::max_digits10);
  outfile << "PROJECT," << csv_field(pd.description) << '\n';
  for (size_t i = 0; i < pd.stats_data.size(); ++i) {
    outfile << csv_field(pd.stats_label[i]) << "," << pd.stats_data[i] << '\n';
  }
  outfile.close();
  if (!outfile) {
    std::cerr << "Error writing file: " << filename << '\n';
    return false;
  }
  return true;
}

// Clear terminal screen
void clear_screen() {
  #ifdef _WIN32
    // Prefer Win32 API to avoid system()
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h == INVALID_HANDLE_VALUE) { std::system("cls"); return; }
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (!GetConsoleScreenBufferInfo(h, &csbi)) { std::system("cls"); return; }
    DWORD cells = csbi.dwSize.X * csbi.dwSize.Y, written;
    COORD home = {0,0};
    FillConsoleOutputCharacter(h, ' ', cells, home, &written);
    FillConsoleOutputAttribute(h, csbi.wAttributes, cells, home, &written);
    SetConsoleCursorPosition(h, home);
  #else
    // POSIX: send ANSI clear + move-home (works in bash, xterm, most terminals)
    std::cout << "\x1b[2J\x1b[H" << std::flush;
  #endif
}

// Prompt for a string, provide prompt text. Trim whitespace from response.
std::string prompt_string_trim(const std::string& prompt) {
  std::string response;
  std::cout << prompt << std::flush;
  if (!std::getline(std::cin, response)) return "";
  return trim(response);
}

// Prompt for filename
std::string prompt_filename(const std::string& prompt = "\nEnter filename: ") {
  return prompt_string_trim(prompt);
}

// Prompt for an integer in range; return a value below the minimum on EOF.
int prompt_range(const std::string &p_prompt, int p_min, int p_max) {
  while (true) {
    std::cout << p_prompt << " (Enter a number between " << p_min << " and " << p_max << ") : ";
    std::string response;
    if (!std::getline(std::cin, response)) return p_min - 1;
    std::istringstream input(trim(response));
    int value;
    if (input >> value && input.eof() && value >= p_min && value <= p_max) return value;
    std::cout << "Error: invalid selection.\n";
  }
}

// After menu option processed ask user to press enter to return to the menu
void prompt_continue() {
  prompt_string_trim("\nPress enter to continue to the menu: ");
}

// Confirm user is sure they want to quit and lose unsaved data
bool prompt_confirm_quit(const ProjectData& pd) {
  if (pd.stats_data.empty()) return true;
  std::cout << "\a\nARE YOU SURE YOU WANT TO QUIT? ANY UNSAVED DATA WILL BE LOST!\n";
  std::string response = prompt_string_trim("Enter Q to quit, or any other key to return to the menu: ");
  return response == "Q" || response == "q" || std::cin.eof();
}

// Warn user existing data will be replaced if the operation succeeds.
bool warn_clear_data(ProjectData& pd) {
  if (pd.stats_data.empty()) return true;
  std::cout << "\a\nWARNING! Existing [" << pd.stats_data.size() << "] data values will be replaced if you continue.\n";
  std::string response = prompt_string_trim("Enter Y to continue, or N to keep data and return to the menu: ");
  return response == "Y" || response == "y";
}

// Prompt user to enter stats data into a temporary project.
bool get_data(ProjectData& pd, int p_count) {
  pd.stats_label.clear();
  pd.stats_data.clear();
  pd.stats_data.reserve(p_count);
  for (int i = 0; i < p_count; ++i) {
    std::cout << "\nData [" << i+1 << "]: " << std::endl;
    std::string label;
    while (true) {
      label = prompt_string_trim("Label: ");
      if (!std::cin) return false;
      if (!project_prefix(label)) break;
      std::cout << "PROJECT is a reserved label prefix. Try again.\n";
    }
    double value;
    while (true) {
      std::string response = prompt_string_trim("Value: ");
      if (!std::cin) return false;
      if (parse_number(response, value)) break;
      std::cout << "Invalid number, try again.\n";
    }
    pd.stats_label.push_back(label);
    pd.stats_data.push_back(value);
  }
  return true;
}

// Display stats data entered by user
void display_data(const ProjectData& pd) {
  const std::size_t n = pd.stats_data.size();
  if (n==0) {
    std::cout << "Please load or enter some data first." << std::endl;
  } else {
    std::cout << "\nProject Description: " << pd.description << std::endl;
    std::cout << "\n\nYour data is:\n\n";
    std::cout << "\nCount of values: " << n << std::endl << std::endl;
    for (size_t i = 0; i < pd.stats_data.size(); ++i)
      std::cout << "[" << i+1 << "]\t" << pd.stats_label[i] << "\t: " << pd.stats_data[i] << '\n';
  }
}

// Calculate standard deviation (Sample) for the data set
double stddev(const ProjectData& pd) {
  const std::size_t n = pd.stats_data.size();
  if (n < 2) throw std::domain_error("stddev requires at least two values");

  double sum = 0.0;
  for (double x : pd.stats_data) sum += x;
  double mean = sum / static_cast<double>(n);

  double sumsq = 0.0;
  for (double x : pd.stats_data) {
    double d = x - mean;
    sumsq += d * d;
  }

  double variance = sumsq / static_cast<double>(n - 1); // sample variance
  return std::sqrt(variance);
}

// Calculate the mean value of the data
double mean(const ProjectData& pd) {
  const std::size_t n = pd.stats_data.size();
  if (n == 0) throw std::domain_error("mean requires at least one value");

  double sum = 0.0;
  for (double x : pd.stats_data) sum += x;
  return sum / static_cast<double>(n);
}

void display_project(const ProjectData& pd) {
  std::cout << std::endl << "Project: " << pd.description << std::endl << std::endl;
}

// Centre text within width of box
std::string centre_text(const char border_char, const char pad_char, const int width, const std::string& text) {
  int left_pad = (width- (text.length()+2)) /2;
  int right_pad = width - text.length() - left_pad -2;

  std::string format_text = border_char + std::string(left_pad,pad_char) + text + std::string(right_pad,pad_char) + border_char;
  return format_text;
}

// Check that text fits within width of box
std::string set_display_text(const std::string& text, const int width){
  std::string display_text;
  
  if (text.size()>static_cast<size_t>(width-2)) {
    display_text="?";       // display error indication as text does not fit in box
  } else {
    display_text=text;      // text to display in box
  }
  return display_text;
}

// Display the screen header
void display_header(const ProjectData& pd, const std::string& title, const std::string& subtitle) {
  const int width=80;
  const int height=7;
  const char horizontal_border = '-';
  const char corner = '+';
  const char vertical_border = '|';
  const char space = ' ';
  std::string display_title = set_display_text(title, width);
  std::string display_subtitle = set_display_text(subtitle, width);
 
  clear_screen();
  std::cout << centre_text(corner, horizontal_border, width, "") << std::endl;                      // box top
  for (int i=0; i<height-2; ++i) {
    switch (i) {
      case 1 : 
        std::cout << centre_text(vertical_border, space , width, display_title) << std::endl;       // title
        break;
      case 3 :
        std::cout << centre_text(vertical_border, space , width, display_subtitle) << std::endl;    // subtitle
        break;
      default :
        std::cout << centre_text(vertical_border, space , width, "") << std::endl;                  // box sides
    }
  }
  std::cout << centre_text(corner, horizontal_border, width, "") << std::endl;                      // box bottom
  display_project(pd);
}

void display_menu(ProjectData& pd) {
  display_header(pd,g_screen_title,"MAIN MENU");
  std::cout << " 1. Enter Data"                   << std::endl;
  std::cout << " 2. Display Data"                 << std::endl;
  std::cout << " 3. SAVE Data"                    << std::endl;
  std::cout << " 4. Load Data"                    << std::endl;
  std::cout << " 5. Calculate Statistics"         << std::endl;
  std::cout << " 6. Print Results"                << std::endl;  
  std::cout << "99. Exit"                         << std::endl;
}

void action_one(ProjectData& pd) {
  const int min=1, max=30;
  display_header(pd,g_screen_title,"ENTER DATA");
  if (!warn_clear_data(pd)) return;
  ProjectData entered;
  entered.description=prompt_string_trim("\nEnter a name for your project: ");
  if (!std::cin) return;
  if (entered.description.empty()) entered.description="Unnamed Statistics Project";
  int count_values=prompt_range("How many values do you want to enter?",min,max);
  if (count_values >= min && get_data(entered, count_values)) pd = std::move(entered);
}

void action_two(const ProjectData& pd) {
  display_header(pd, g_screen_title,"DISPLAY DATA");
  display_data(pd);
}

void action_three(const ProjectData& pd) {
  const std::size_t n = pd.stats_data.size();
  std::string filename;
  
  display_header(pd,g_screen_title,"SAVE DATA");
  if (n==0) {
    std::cout << "There is nothing to save. Please enter or load some data." << std::endl;
  } else {
    std::cout << "There are [" << n << "] values in your project." << std::endl;

    filename=prompt_filename();
    if (!filename.empty() && save_data(filename, pd))
      std::cout << "Data saved to file: " << filename << std::endl;
  }
}

void action_four(ProjectData& pd) {
  const std::size_t n = pd.stats_data.size(); // number of entries in stats_data
  std::string filename;                       // Name of file to open
  bool ok_to_continue;                        // If there is existing data, confirm user want to load new data and replace it

  display_header(pd,g_screen_title,"LOAD DATA");
     
  if (n>0) {
    std::cout << "\nYou have existing data. There are " << n << " values in memory." << std::endl;
  }
  // Check if existing data, warn user
  ok_to_continue=warn_clear_data(pd);
  if (!ok_to_continue) {
    // User aborted load new data to keep existing
    std::cout << "\nYour existing data will be kept in memory." << std::endl;
    return;
  }
  
  // Either no data, or user confirmed OK continue
  
  if (n>0) {
    // Warn user existing data will be cleared
    std::cout << "\nExisting data will be replaced only if the load succeeds." << std::endl;
  }
  

  filename=prompt_filename();
  if (filename.empty()) {
    std::cout << "\nNo filename entered." << std::endl;
    return;
  } 
  
  if (load_data(filename, pd)) {
    std::cout << "\nData loaded." << std::endl;
  } else {
    std::cerr << "\nError, no data loaded. Existing data retained." << std::endl;
  }
}

void action_five(ProjectData& pd) {
  const std::size_t n = pd.stats_data.size();   // number of entries in stats_data
  double standard_deviation, mean_value;
  
  display_header(pd,g_screen_title,"CALCULATE");
  
  // Check if there are any values for the calculation
  if (n) {
    std::cout << "\n\nCount of values = " << n << std::endl;
    if (n >= 2) {
      standard_deviation=stddev(pd);
      std::cout << "\n\nStandard Deviation (Sample) = " << standard_deviation << std::endl;
    } else {
      std::cout << "\n\nStandard Deviation (Sample) = undefined (requires two observations)" << std::endl;
    }
    mean_value=mean(pd);
    std::cout << "\n\nMean = " << mean_value << std::endl <<std::endl;
  } else {
    std::cout << "Please enter or load some data for the calculations!" << std::endl;
  }
}

// Print a human-readable text report, not a raw-data CSV interchange file.
void action_six(const ProjectData& pd) {
  const std::size_t n = pd.stats_data.size();   // number of entries in stats_data
  double standard_deviation, mean_value;
  std::string filename;
  
  display_header(pd,g_screen_title,"PRINT RESULTS");
  
  // Check if there are any values to print
  if (n) {
    // Write results to a text file
    

    filename=prompt_filename();
    if (filename.empty()) return;
    std::ofstream outfile(filename);
    if (!outfile.is_open()) {
      std::cerr << "Could not open file: " + filename;
    } else {
  
      // Write description
      outfile << "Statistics Project: " << pd.description << std::endl;
      outfile << "\nData:" << std::endl;
    
      // Write data
      for (size_t i = 0; i < pd.stats_data.size(); ++i) {
        outfile << "[" << i+1 << "]\t" << pd.stats_label[i] << "\t : " << "\t" << pd.stats_data[i] << std::endl;
      }
      outfile << std::endl;
    
      // Write statistics results
      outfile << "\nResults:" << std::endl;
      outfile << "Count of values = " << n << std::endl;
      if (n >= 2) {
        standard_deviation=stddev(pd);
        outfile << "Standard Deviation (Sample) = " << standard_deviation << std::endl;
      } else {
        outfile << "Standard Deviation (Sample) = undefined (requires two observations)" << std::endl;
      }
      mean_value=mean(pd);
      outfile << "Mean = " << mean_value << std::endl <<std::endl;
      outfile.close(); 
    
      if (outfile) std::cout << "\nYour results were printed to file: " << filename << std::endl;
      else std::cerr << "Error writing file: " << filename << '\n';
    }
  } else {
    std::cout << "Please enter or load some data for the calculations!" << std::endl;
  }
}

bool action_quit(const ProjectData& pd) {
  bool confirm_quit=false;    // check user sure they want to quit!
  display_header(pd,g_screen_title,"EXIT");
  
  // Double-check user really wants to quit program
  confirm_quit=prompt_confirm_quit(pd);
  return confirm_quit;
}

// Check menu option selected and execute it
bool process_option(int p_option, ProjectData& pd) {
  bool quit=false;
  
  switch (p_option) {
    case 1:
      action_one(pd);
      break;
    case 2:
      action_two(pd);
      break;
    case 3:
      action_three(pd);
      break;
    case 4:
      action_four(pd);
      break;
    case 5:
      action_five(pd);
      break;
    case 6:
      action_six(pd);
      break;
    case 99:                    // Quit, exit program
      quit=action_quit(pd);
      break;
    default:
      std::cout << "Invalid option." << std::endl;
    }
  // prompt user to continue unless they confirmed they want to quit the program
  if (!quit && p_option!=99) {
    prompt_continue();
  }
  return quit;
}

void exit_message() {
 std::cout << "Goodbye!" << std::endl; 
}

int main(int argc, char* argv[]) {
  const int min=1, max=99;
  std::vector<std::string> args(argv, argv + argc);   // easy to use: args as vector<string>
  bool exit_menu=false;
  int option;

  // Create the struct and initialize
  ProjectData pd;
  pd.description = "No project data entered";     // header information
  pd.stats_label = {};                            // data labels initialized as empty   
  pd.stats_data = {};                             // data values initialized as empty
  
  // simple help
  if (argc > 1 && (args[1] == "-h" || args[1] == "--help")) {
    std::cout << "Usage: stats [<filename>]" << std::endl
              << "             [-h | --help]" << std::endl;
    return EXIT_SUCCESS;
  }

  // If filename provided as argument, load data
  if (argc > 1 && !load_data(args[1], pd)) return EXIT_FAILURE;
  
  do {
    display_menu(pd);
    option=prompt_range(std::string("\nPlease select an option."),min,max);
    if (option < min) break; // EOF
    exit_menu=process_option(option, pd);
  } while (!exit_menu);

  exit_message();
  
  return EXIT_SUCCESS;
}

